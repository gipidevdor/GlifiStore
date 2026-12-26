# Qualificazione appaiata di concorrenza, commit e letture V3

60 osservazioni indipendenti accettate in 4 profili completi.
Revisione di base `0bc7d66e3e0ce38bf74ebaa8e69a25807858180d`. Manifesto candidato `fc0d600945a45f2cfd6536e133caa8b4ecafa8e1bd25c4c246c87a89c6682e44`.

[Tabella CSV completa](paired-summary.csv) · [Dati grezzi](paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 177,88 → 190,82 | 1.059× [1.008, 1.178] | 178,25 → 179,12 | 1.005× [0.857, 1.116] | 253,57 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.423,02 → 1.526,59 | 1.059× [1.008, 1.178] | 1.426,02 → 1.432,98 | 1.005× [0.857, 1.116] | 2.028,56 |
| Letture completate | op/s | 1.332,34 → 1.426,55 | 1.056× [1.002, 1.181] | 1.326,08 → 1.323,91 | 0.998× [0.855, 1.110] | 1.837,15 |
| Scrittura completata · P95 | ms | 15,961 → 14,972 | 0.936× [0.935, 0.997] | 15,951 → 14,969 | 0.938× [0.872, 1.062] | 4,037 |
| Lettura completata · P99 | µs | 402,500 → 174,958 | 0.454× [0.419, 0.482] | 475,125 → 284,333 | 0.587× [0.567, 0.630] | 135,209 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 18,00 → 17,87 | 0.974× [0.884, 0.993] | 18,52 → 18,97 | 1.025× [0.967, 1.412] | 8,57 |
| Picco RSS del processo a fine telemetria | MiB | 10,797 → 10,891 | 1.006× [0.994, 1.010] | 11,922 → 12,047 | 1.010× [1.001, 1.013] | 7,766 |

## Risultati completi per profilo

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,649 → 10,826 | 1.010× [0.929, 1.049] | 10,776 → 10,758 | 0.996× [0.973, 1.231] | 4,152 |
| Operazioni completate (totale) | op/s | 442,76 → 382,04 | 0.878× [0.863, 0.924] | 410,96 → 400,40 | 0.969× [0.953, 1.025] | 520,63 |
| Operazioni completate, checkpoint finale incluso | op/s | 409,74 → 358,85 | 0.883× [0.876, 0.929] | 384,37 → 375,15 | 0.971× [0.958, 1.011] | 507,63 |
| Scritture completate, checkpoint finale incluso | op/s | 204,87 → 179,42 | 0.883× [0.876, 0.929] | 192,18 → 187,58 | 0.971× [0.958, 1.011] | 253,81 |
| Letture completate | op/s | 221,38 → 191,02 | 0.878× [0.863, 0.924] | 205,48 → 200,20 | 0.969× [0.953, 1.025] | 260,31 |
| Lettura completata · frequenza di servizio | op/s | 54.541,52 → 66.998,17 | 1.140× [1.106, 1.638] | 34.672,67 → 42.414,44 | 1.249× [1.223, 1.463] | 155.059,04 |
| Preparazione | ms | 27,462 → 29,143 | 1.061× [1.050, 1.088] | 48,643 → 48,142 | 0.986× [0.968, 0.993] | 21,122 |
| Durata totale del carico | ms | 144,547 → 167,523 | 1.139× [1.082, 1.159] | 155,732 → 159,839 | 1.032× [0.976, 1.049] | 122,928 |
| Scritture completate | op/s | 221,38 → 191,02 | 0.878× [0.863, 0.924] | 205,48 → 200,20 | 0.969× [0.953, 1.025] | 260,31 |
| Scrittura completata · frequenza di servizio | op/s | 221,42 → 191,10 | 0.878× [0.863, 0.924] | 205,58 → 200,30 | 0.969× [0.953, 1.025] | 260,44 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 13,021 → 14,687 | 1.168× [1.128, 1.230] | 25,208 → 25,626 | 0.989× [0.830, 1.017] | 4,750 |
| Lettura completata · P95 | µs | 85,334 → 53,833 | 0.645× [0.631, 0.993] | 127,958 → 85,417 | 0.735× [0.558, 0.746] | 12,958 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1,458 | 1.250× [1.115, 1.500] | 1,208 → 1,250 | 0.923× [0.912, 1.035] | 4,334 |
| Lettura completata · massimo dei campioni | µs | 253,625 → 98 | 0.420× [0.162, 0.445] | 321,542 → 125,125 | 0.365× [0.341, 0.389] | 39,750 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 3,516 → 4,069 | 1.157× [1.031, 1.314] | 4,016 → 3,991 | 1.007× [0.991, 1.133] | 3,891 |
| Scrittura completata · P95 | ms | 14,852 → 14,998 | 1.070× [0.952, 1.074] | 14,137 → 15,027 | 1.002× [0.989, 1.076] | 4,147 |
| Scrittura completata · minimo dei campioni | ms | 2,953 → 2,952 | 1.000× [0.989, 1.042] | 3,008 → 2,952 | 0.985× [0.981, 0.991] | 2,942 |
| Scrittura completata · massimo dei campioni | ms | 15,037 → 16,019 | 1.065× [1.003, 1.065] | 15,939 → 15,084 | 0.946× [0.883, 1.134] | 8,617 |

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
| Picco RSS | MiB | 10,016 → 10,016 | 1.000× [1.000, 1.000] | 10,406 → 10,375 | 0.994× [0.993, 1.018] | 6,969 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0680 → 0,0211 | 0.468× [0.218, 0.753] | 0,0276 → 0,0278 | 0.946× [0.632, 1.018] | 0,0116 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 205 → 204 | 1.005× [0.981, 1.005] | 205 → 204 | 0.995× [0.990, 0.995] | 142 |
| CPU di sistema | ms | 7,146 → 13,864 | 1.668× [1.023, 2.240] | 12,765 → 12,988 | 1.017× [0.997, 1.582] | 5,340 |
| CPU totale | ms | 13,195 → 24,897 | 1.643× [1.040, 2.177] | 22,868 → 23,230 | 1.016× [0.993, 1.483] | 6,208 |
| CPU utente | ms | 6,049 → 11,033 | 1.613× [1.062, 2.102] | 10,103 → 10,242 | 1.014× [0.988, 1.375] | 0,868 |
| Occupazione CPU del processo | % | 9,63 → 14,48 | 1.443× [0.961, 1.878] | 13,96 → 14,53 | 1.041× [0.962, 1.413] | 5,23 |
| RSS corrente a fine telemetria | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,234 → 10,203 | 0.994× [0.992, 1.019] | 6,922 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 25,727 → 22,198 | 0.878× [0.863, 0.924] | 23,879 → 23,266 | 0.969× [0.953, 1.025] | 3,591 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,315 → 3,622 | 0.533× [0.252, 0.815] | 4,469 → 4,441 | 0.976× [0.664, 0.994] | 1,383 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 60 → 61 | 0.984× [0.958, 1.017] | 60 → 62 | 0.983× [0.939, 1.347] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,016 → 10,016 | 1.000× [1.000, 1.000] | 10,406 → 10,375 | 0.994× [0.993, 1.018] | 6,969 |
| Intervallo wall della telemetria | ms | 144,547 → 167,523 | 1.139× [1.082, 1.159] | 155,732 → 159,839 | 1.032× [0.976, 1.049] | 122,928 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 10,774 → 11,541 | 1.008× [0.996, 1.075] | 10,737 → 11,286 | 1.002× [0.999, 1.068] | 3,366 |
| Operazioni completate (totale) | op/s | 805,07 → 837,59 | 1.044× [1.028, 1.046] | 843,10 → 831,81 | 1.019× [0.967, 1.070] | 1.021,97 |
| Operazioni completate, checkpoint finale incluso | op/s | 753,98 → 778,78 | 1.041× [1.021, 1.043] | 788,26 → 777,62 | 1.018× [0.969, 1.060] | 995,22 |
| Scritture completate, checkpoint finale incluso | op/s | 188,49 → 194,69 | 1.041× [1.021, 1.043] | 197,06 → 194,41 | 1.018× [0.969, 1.060] | 248,80 |
| Letture completate | op/s | 603,80 → 628,20 | 1.044× [1.028, 1.046] | 632,32 → 623,86 | 1.019× [0.967, 1.070] | 766,47 |
| Lettura completata · frequenza di servizio | op/s | 47.081,88 → 61.394,07 | 1.222× [1.201, 1.304] | 27.898,60 → 47.144,63 | 1.465× [1.292, 1.690] | 87.160,05 |
| Preparazione | ms | 27,950 → 29,086 | 1.041× [0.917, 1.087] | 47,612 → 45,635 | 0.929× [0.905, 1.008] | 22,111 |
| Durata totale del carico | ms | 158,992 → 152,819 | 0.958× [0.956, 0.973] | 151,821 → 153,881 | 0.981× [0.934, 1.034] | 125,249 |
| Scritture completate | op/s | 201,27 → 209,40 | 1.044× [1.028, 1.046] | 210,77 → 207,95 | 1.019× [0.967, 1.070] | 255,49 |
| Scrittura completata · frequenza di servizio | op/s | 201,39 → 209,47 | 1.044× [1.027, 1.046] | 210,83 → 208,09 | 1.019× [0.967, 1.070] | 255,69 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 15,376 → 15,625 | 1.016× [0.830, 1.176] | 30,750 → 22,354 | 0.837× [0.720, 0.984] | 7,874 |
| Lettura completata · P95 | µs | 89,042 → 65,958 | 0.655× [0.640, 0.825] | 134,584 → 77,292 | 0.605× [0.492, 0.684] | 31,333 |
| Lettura completata · minimo dei campioni | µs | 1,209 → 1,208 | 1.000× [0.792, 1.208] | 1,541 → 1,083 | 0.757× [0.684, 0.961] | 2,625 |
| Lettura completata · massimo dei campioni | µs | 269,167 → 111,250 | 0.431× [0.377, 0.714] | 391,041 → 123,583 | 0.370× [0.316, 0.379] | 54,958 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,008 → 3,987 | 0.978× [0.975, 0.995] | 3,944 → 3,981 | 0.991× [0.775, 1.012] | 3,988 |
| Scrittura completata · P95 | ms | 14,996 → 15,041 | 1.004× [0.987, 1.063] | 14,890 → 14,012 | 0.996× [0.890, 1.001] | 4,052 |
| Scrittura completata · minimo dei campioni | ms | 2,963 → 2,935 | 1.009× [0.974, 1.071] | 2,937 → 2,941 | 0.997× [0.989, 1.031] | 2,980 |
| Scrittura completata · massimo dei campioni | ms | 15,904 → 16,257 | 1.022× [0.987, 1.115] | 14,980 → 15,006 | 1.003× [0.934, 1.060] | 7,221 |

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
| Picco RSS | MiB | 10,219 → 10,172 | 0.997× [0.986, 0.998] | 10,828 → 10,750 | 0.993× [0.990, 0.993] | 7,219 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0323 → 0,0360 | 1.112× [0.961, 2.412] | 0,0399 → 0,0443 | 1.101× [0.876, 1.957] | 0,0217 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 216 → 214 | 1.014× [0.973, 1.037] | 211 → 210 | 0.995× [0.973, 1.000] | 193 |
| CPU di sistema | ms | 13,033 → 12,498 | 0.959× [0.491, 1.016] | 13,006 → 12,440 | 1.024× [0.568, 1.124] | 5,893 |
| CPU totale | ms | 23,912 → 23,123 | 0.967× [0.523, 1.022] | 23,986 → 23,015 | 1.000× [0.602, 1.112] | 7,108 |
| CPU utente | ms | 10,879 → 10,625 | 0.977× [0.562, 1.029] | 10,980 → 10,575 | 0.974× [0.643, 1.098] | 1,215 |
| Occupazione CPU del processo | % | 15,04 → 14,69 | 1.012× [0.537, 1.067] | 15,80 → 14,96 | 1.020× [0.644, 1.075] | 5,68 |
| RSS corrente a fine telemetria | MiB | 10,016 → 9,969 | 0.997× [0.978, 0.998] | 10,625 → 10,547 | 0.993× [0.990, 0.993] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 23,390 → 24,334 | 1.044× [1.028, 1.046] | 24,494 → 24,166 | 1.019× [0.967, 1.070] | 3,524 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,140 → 5,604 | 1.063× [0.920, 2.348] | 6,054 → 6,821 | 1.080× [0.907, 1.829] | 2,720 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 88 | 1.035× [0.902, 1.060] | 97 → 98 | 1.010× [0.932, 1.042] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,219 → 10,172 | 0.997× [0.986, 0.998] | 10,828 → 10,750 | 0.993× [0.990, 0.993] | 7,219 |
| Intervallo wall della telemetria | ms | 158,992 → 152,819 | 0.958× [0.956, 0.973] | 151,821 → 153,881 | 0.981× [0.934, 1.034] | 125,249 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,757 → 10,672 | 0.908× [0.884, 0.914] | 10,601 → 9,580 | 0.892× [0.821, 1.134] | 4,270 |
| Operazioni completate (totale) | op/s | 1.522,68 → 1.630,34 | 1.056× [1.002, 1.181] | 1.515,52 → 1.513,04 | 0.998× [0.855, 1.110] | 2.099,60 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.423,02 → 1.526,59 | 1.059× [1.008, 1.178] | 1.426,02 → 1.432,98 | 1.005× [0.857, 1.116] | 2.028,56 |
| Scritture completate, checkpoint finale incluso | op/s | 177,88 → 190,82 | 1.059× [1.008, 1.178] | 178,25 → 179,12 | 1.005× [0.857, 1.116] | 253,57 |
| Letture completate | op/s | 1.332,34 → 1.426,55 | 1.056× [1.002, 1.181] | 1.326,08 → 1.323,91 | 0.998× [0.855, 1.110] | 1.837,15 |
| Lettura completata · frequenza di servizio | op/s | 26.245,78 → 33.735,17 | 1.387× [1.241, 1.884] | 20.590,97 → 24.012,75 | 1.166× [1.006, 1.208] | 38.540,17 |
| Preparazione | ms | 28,720 → 27,904 | 0.972× [0.955, 1.098] | 47,114 → 48,087 | 0.994× [0.940, 1.102] | 20,805 |
| Durata totale del carico | ms | 168,125 → 157,022 | 0.947× [0.846, 0.998] | 168,919 → 169,196 | 1.002× [0.901, 1.169] | 121,928 |
| Scritture completate | op/s | 190,33 → 203,79 | 1.056× [1.002, 1.181] | 189,44 → 189,13 | 0.998× [0.855, 1.110] | 262,45 |
| Scrittura completata · frequenza di servizio | op/s | 190,51 → 203,97 | 1.056× [1.002, 1.181] | 189,60 → 189,34 | 0.999× [0.855, 1.110] | 262,73 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 23,541 → 21,834 | 0.919× [0.608, 0.927] | 29,583 → 31,479 | 1.064× [0.940, 1.295] | 14,416 |
| Lettura completata · P95 | µs | 151,417 → 102,458 | 0.709× [0.562, 0.779] | 205,083 → 140,750 | 0.680× [0.607, 1.096] | 84,334 |
| Lettura completata · P99 | µs | 402,500 → 174,958 | 0.454× [0.419, 0.482] | 475,125 → 284,333 | 0.587× [0.567, 0.630] | 135,209 |
| Lettura completata · minimo dei campioni | µs | 1,542 → 1,458 | 0.972× [0.865, 0.973] | 1,875 → 1,333 | 0.695× [0.689, 1.402] | 2,625 |
| Lettura completata · massimo dei campioni | µs | 440,458 → 236,292 | 0.564× [0.536, 0.699] | 594,083 → 292,292 | 0.522× [0.446, 0.567] | 203,333 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,040 → 4,005 | 0.991× [0.770, 1.022] | 4,076 → 4,077 | 1.013× [1.000, 1.051] | 3,954 |
| Scrittura completata · P95 | ms | 15,961 → 14,972 | 0.936× [0.935, 0.997] | 15,951 → 14,969 | 0.938× [0.872, 1.062] | 4,037 |
| Scrittura completata · minimo dei campioni | ms | 3,048 → 2,899 | 0.951× [0.946, 0.974] | 2,960 → 3,038 | 1.027× [0.737, 1.039] | 2,999 |
| Scrittura completata · massimo dei campioni | ms | 16,012 → 15,024 | 0.937× [0.889, 1.001] | 16,008 → 17,020 | 1.064× [0.739, 1.064] | 7,493 |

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
| Picco RSS | MiB | 10,797 → 10,891 | 1.006× [0.994, 1.010] | 11,922 → 12,047 | 1.010× [1.001, 1.013] | 7,766 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0435 → 0,0427 | 1.179× [0.521, 1.700] | 0,0416 → 0,0463 | 1.112× [0.467, 2.278] | 0,0370 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 347 → 315 | 0.910× [0.724, 0.928] | 309 → 327 | 1.019× [1.006, 1.243] | 343 |
| CPU di sistema | ms | 16,540 → 15,220 | 0.920× [0.750, 0.983] | 16,547 → 16,174 | 0.977× [0.938, 1.750] | 8,226 |
| CPU totale | ms | 30,255 → 28,311 | 0.922× [0.748, 0.990] | 32,649 → 31,629 | 0.969× [0.924, 1.651] | 10,529 |
| CPU utente | ms | 13,124 → 13,074 | 0.924× [0.746, 1.000] | 16,102 → 15,455 | 0.960× [0.909, 1.557] | 2,303 |
| Occupazione CPU del processo | % | 18,00 → 17,87 | 0.974× [0.884, 0.993] | 18,52 → 18,97 | 1.025× [0.967, 1.412] | 8,57 |
| RSS corrente a fine telemetria | MiB | 10,250 → 10,203 | 1.000× [0.973, 1.016] | 11,312 → 11,266 | 0.997× [0.990, 1.006] | 7,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 22,119 → 23,683 | 1.056× [1.002, 1.181] | 22,015 → 21,979 | 0.998× [0.855, 1.110] | 3,620 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,388 → 6,712 | 1.116× [0.520, 1.439] | 7,029 → 7,828 | 1.114× [0.547, 2.052] | 4,495 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 118 | 0.976× [0.894, 1.073] | 164 → 170 | 1.030× [1.000, 1.094] | 18 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,797 → 10,891 | 1.006× [0.994, 1.010] | 11,922 → 12,047 | 1.010× [1.001, 1.013] | 7,766 |
| Intervallo wall della telemetria | ms | 168,125 → 157,022 | 0.947× [0.846, 0.998] | 168,919 → 169,196 | 1.002× [0.901, 1.169] | 121,928 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,367 → 10,404 | 0.991× [0.915, 1.017] | 11,494 → 12,367 | 0.999× [0.995, 1.176] | 3,776 |
| Operazioni completate (totale) | op/s | 345,15 → 363,21 | 1.052× [0.980, 1.087] | 345,07 → 361,23 | 1.047× [0.958, 1.105] | 510,38 |
| Operazioni completate, checkpoint finale incluso | op/s | 340,35 → 357,94 | 1.052× [0.981, 1.086] | 340,23 → 355,02 | 1.043× [0.958, 1.103] | 506,70 |
| Scritture completate, checkpoint finale incluso | op/s | 170,17 → 178,97 | 1.052× [0.981, 1.086] | 170,12 → 177,51 | 1.043× [0.958, 1.103] | 253,35 |
| Letture completate | op/s | 172,57 → 181,60 | 1.052× [0.980, 1.087] | 172,53 → 180,62 | 1.047× [0.958, 1.105] | 255,19 |
| Lettura completata · frequenza di servizio | op/s | 91.463,98 → 102.189,00 | 1.105× [0.940, 1.326] | 56.747,07 → 64.223,43 | 1.132× [1.039, 1.181] | 176.868,14 |
| Preparazione | ms | 22,912 → 24,280 | 1.107× [0.981, 1.112] | 33,205 → 34,081 | 1.006× [0.998, 1.051] | 15,306 |
| Durata totale del carico | ms | 741,712 → 704,836 | 0.950× [0.920, 1.021] | 741,888 → 708,685 | 0.955× [0.905, 1.044] | 501,590 |
| Scritture completate | op/s | 172,57 → 181,60 | 1.052× [0.980, 1.087] | 172,53 → 180,62 | 1.047× [0.958, 1.105] | 255,19 |
| Scrittura completata · frequenza di servizio | op/s | 172,60 → 181,63 | 1.052× [0.980, 1.087] | 172,56 → 180,64 | 1.047× [0.958, 1.105] | 255,23 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,417 → 13,959 | 1.139× [0.899, 1.207] | 23,084 → 23,020 | 0.921× [0.886, 1.060] | 5,042 |
| Lettura completata · P95 | µs | 18,500 → 21,084 | 1.140× [0.931, 1.585] | 30,208 → 36,083 | 1.109× [1.017, 1.246] | 8 |
| Lettura completata · P99 | µs | 81,458 → 43,416 | 0.533× [0.294, 0.666] | 122,584 → 86,625 | 0.707× [0.649, 0.788] | 12,500 |
| Lettura completata · minimo dei campioni | µs | 1,416 → 1,500 | 1.088× [0.892, 1.636] | 1,500 → 1,375 | 0.917× [0.730, 1.423] | 4,750 |
| Lettura completata · massimo dei campioni | µs | 297,208 → 58,417 | 0.219× [0.164, 0.249] | 377,167 → 119,042 | 0.333× [0.211, 0.356] | 36,375 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 4,900 → 4,079 | 0.827× [0.825, 1.181] | 4,795 → 4,106 | 0.856× [0.824, 1.198] | 3,996 |
| Scrittura completata · P95 | ms | 16,004 → 15,906 | 0.993× [0.942, 0.999] | 16,006 → 15,969 | 0.996× [0.991, 0.998] | 4,023 |
| Scrittura completata · P99 | ms | 16,981 → 17,005 | 1.000× [0.944, 1.060] | 16,937 → 16,015 | 0.946× [0.843, 1.059] | 4,881 |
| Scrittura completata · minimo dei campioni | ms | 3,031 → 2,925 | 0.964× [0.956, 1.003] | 2,994 → 2,901 | 0.974× [0.947, 0.977] | 3,000 |
| Scrittura completata · massimo dei campioni | ms | 16,986 → 17,029 | 1.001× [0.999, 1.347] | 21,818 → 16,026 | 0.735× [0.672, 1.059] | 7,568 |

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
| Picco RSS | MiB | 8,969 → 8,891 | 0.991× [0.990, 0.998] | 9,281 → 9,297 | 1.002× [0.995, 1.007] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,235 → 1,235 | 1.000× [1.000, 1.000] | 1,215 → 1,215 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0143 → 0,0289 | 2.056× [0.477, 2.216] | 0,0168 → 0,0186 | 1.110× [0.581, 2.326] | 0,0074 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 845 → 839 | 0.993× [0.987, 1.002] | 843 → 841 | 0.998× [0.993, 1.007] | 572 |
| CPU di sistema | ms | 62,100 → 64,117 | 0.845× [0.807, 1.267] | 62,255 → 61,562 | 0.977× [0.783, 1.216] | 28,441 |
| CPU totale | ms | 111,914 → 106,120 | 0.827× [0.812, 1.241] | 112,062 → 104,939 | 0.934× [0.777, 1.215] | 31,774 |
| CPU utente | ms | 49,814 → 40,779 | 0.819× [0.800, 1.208] | 49,379 → 43,377 | 0.878× [0.770, 1.213] | 3,333 |
| Occupazione CPU del processo | % | 14,77 → 15,06 | 0.883× [0.871, 1.215] | 14,56 → 14,81 | 0.977× [0.858, 1.163] | 6,33 |
| RSS corrente a fine telemetria | MiB | 8,797 → 8,719 | 0.991× [0.989, 0.998] | 9,109 → 9,125 | 1.002× [0.995, 1.007] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 23,720 → 24,961 | 1.052× [0.980, 1.087] | 23,715 → 24,826 | 1.047× [0.958, 1.105] | 3,497 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,631 → 20,128 | 1.953× [0.487, 2.038] | 12,436 → 13,191 | 1.061× [0.607, 2.105] | 3,701 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 69 → 69 | 1.000× [0.986, 1.014] | 69 → 70 | 1.043× [0.800, 1.045] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,969 → 8,891 | 0.991× [0.990, 0.998] | 9,281 → 9,297 | 1.002× [0.995, 1.007] | 6,859 |
| Intervallo wall della telemetria | ms | 741,712 → 704,836 | 0.950× [0.920, 1.021] | 741,888 → 708,685 | 0.955× [0.905, 1.044] | 501,590 |
