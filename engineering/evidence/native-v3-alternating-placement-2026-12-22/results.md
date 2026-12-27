# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `d31846e04f5f00fac4b13ddeea11de848f3f4338`. Manifesto candidato `94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le misure storiche complete sono nello snapshot locale `2444dcb36d17d19d6eddf77a39c21f186ceea48d`. Il [record della campagna](README.md) riporta i comandi di recupero.

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 316.827,57 → 319.941,66 | 1.000× [0.987, 1.023] | 276.635,26 → 273.066,67 | 1.003× [0.980, 1.009] | 357.012,12 |
| Lettura completata · P50 | µs | 33,042 → 32,542 | 0.981× [0.976, 1.005] | 39,188 → 39,083 | 1.001× [0.993, 1.009] | 15,292 |
| Lettura completata · P99 | µs | 68,583 → 70,959 | 1.028× [1.002, 1.113] | 101,625 → 95,791 | 0.994× [0.915, 1.001] | 83,750 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 727,39 → 734,36 | 1.005× [0.989, 1.012] | 743,11 → 751,72 | 1.005× [0.997, 1.027] | 609,38 |
| Picco RSS del processo a fine telemetria | MiB | 10,375 → 10,469 | 1.008× [1.003, 1.014] | 12,453 → 12,516 | 1.005× [1.000, 1.015] | 8,203 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 57,51 → 85,91 | 1.444× [1.371, 1.601] | 61,59 → 81,28 | 1.320× [1.287, 1.352] | 230,18 |
| Operazioni completate, checkpoint finale incluso | op/s | 460,05 → 687,24 | 1.444× [1.371, 1.601] | 492,72 → 650,23 | 1.320× [1.287, 1.352] | 1.841,44 |
| Letture completate | op/s | 402,54 → 601,34 | 1.444× [1.371, 1.601] | 431,13 → 568,95 | 1.320× [1.287, 1.352] | 1.673,70 |
| Scrittura completata · P95 | ms | 19,020 → 13,280 | 0.699× [0.631, 0.702] | 19,100 → 15,029 | 0.765× [0.750, 0.943] | 7,614 |
| Lettura completata · P99 | µs | 544,333 → 586,292 | 0.979× [0.679, 1.196] | 676,834 → 643,125 | 0.967× [0.913, 1.000] | 125,083 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 14,42 → 12,41 | 1.141× [0.732, 1.183] | 10,60 → 11,48 | 1.034× [0.996, 1.112] | 9,57 |
| Picco RSS del processo a fine telemetria | MiB | 10,391 → 10,516 | 1.008× [0.999, 1.017] | 12,281 → 12,344 | 1.006× [1.001, 1.018] | 7,766 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 352.226,1 → 356.133,0 | 1.011× [0.989, 1.016] | 354.517,0 → 358.620,2 | 1.011× [1.007, 1.012] | 310.770,8 |
| Commit e checkpoint | ms | 608,797 → 576,305 | 0.921× [0.903, 0.985] | 618,505 → 583,470 | 0.934× [0.907, 1.023] | 115,333 |
| Righe durevoli | righe/s | 289.102,0 → 294.781,3 | 1.016× [1.005, 1.027] | 290.761,6 → 295.854,9 | 1.022× [1.005, 1.023] | 299.842,8 |
| Righe, tutte le fasi previste | righe/s | 289.102,0 → 294.781,3 | 1.016× [1.005, 1.027] | 205.627,1 → 208.590,8 | 1.022× [1.010, 1.027] | 299.842,8 |
| File principale | MiB | 143,344 → 129,797 | 0.905× [0.905, 0.905] | 273,281 → 259,734 | 0.950× [0.950, 0.950] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,121 → 2,941 | 0.942× [0.929, 0.942] | 6,063 → 5,883 | 0.970× [0.961, 0.970] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.015] | 11,844 |
| Riapertura | ms | 0,377 → 0,381 | 1.001× [0.988, 1.051] | 0,391 → 0,377 | 0.962× [0.699, 1.051] | 1,036 |
| SUM filtrata · prima chiamata | ms | 88,929 → 84,822 | 0.960× [0.949, 1.004] | 71,337 → 76,538 | 1.073× [0.981, 1.085] | 59,669 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 184,958 → 200,458 | 1.092× [1.084, 1.129] | 345,583 → 368,708 | 1.009× [0.941, 1.088] | 175,667 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 → 2,750 | 1.100× [0.551, 1.140] | 2,625 → 2,292 | 0.873× [0.831, 1.250] | 20 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,980 → 10,667 | 0.971× [0.962, 0.999] | 13,170 → 12,141 | 0.924× [0.896, 1.021] | 10,910 |
| Ordinamento non indicizzato · P50 | ms | 23,146 → 23,032 | 0.994× [0.985, 1.008] | 25,428 → 24,797 | 0.974× [0.963, 0.977] | 34,263 |
| JOIN e aggregazione · P50 | ms | 30,363 → 25,638 | 0.844× [0.840, 0.845] | 31,940 → 27,417 | 0.858× [0.849, 0.876] | 23,761 |
| JOIN di tre tabelle · P50 | µs | 123,333 → 108,417 | 0.898× [0.879, 0.953] | 206,292 → 189,750 | 0.920× [0.739, 1.029] | 46,709 |
| Funzione finestra di rango · P50 | µs | 92,916 → 93,708 | 1.031× [0.982, 1.076] | 126,833 → 124,875 | 0.985× [0.936, 1.050] | 123,541 |
| Picco RSS del processo a fine telemetria | MiB | 36,828 → 36,797 | 0.999× [0.998, 1.001] | 37,250 → 28,797 | 0.773× [0.772, 1.003] | 26,547 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,992 → 4,826 | 0.967× [0.967, 0.967] | 16,333 → 8,411 | 0.515× [0.515, 0.515] | 7,353 |
| Durata totale della scansione | ms | 445,957 → 443,617 | 0.995× [0.995, 0.995] | 429,438 → 411,249 | 0.958× [0.958, 0.958] | 422,382 |
| Lettura logica con aperture e verifica | GiB/s | 2,242 → 2,254 | 1.005× [1.005, 1.005] | 2,329 → 2,432 | 1.044× [1.044, 1.044] | 2,368 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 1,258 | 0.501× [0.501, 0.501] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,767 → 4,751 | 0.997× [0.997, 0.997] | 9,527 → 4,771 | 0.501× [0.501, 0.501] | 2,033 |
| Picco RSS del processo a fine telemetria | MiB | 56,531 → 56,781 | 1.004× [1.004, 1.004] | 56,219 → 56,641 | 1.008× [1.008, 1.008] | 46,531 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,922 → 2,923 | 1.000× [1.000, 1.000] | 5,651 → 2,881 | 0.510× [0.510, 0.510] | 7,222 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,084 |
| Operazioni completate (totale) | op/s | 72.693,71 → 73.802,70 | 1.014× [1.014, 1.027] | 53.330,09 → 53.873,01 | 1.008× [1.007, 1.010] | 250.806,30 |
| Letture completate | op/s | 72.693,71 → 73.802,70 | 1.014× [1.014, 1.027] | 53.330,09 → 53.873,01 | 1.008× [1.007, 1.010] | 250.806,30 |
| Lettura completata · frequenza di servizio | op/s | 73.840,86 → 75.065,96 | 1.016× [1.013, 1.029] | 53.955,28 → 54.551,75 | 1.008× [1.008, 1.011] | 266.308,26 |
| Preparazione | ms | 33,715 → 30,351 | 0.894× [0.779, 0.900] | 55,766 → 49,115 | 0.862× [0.839, 1.041] | 20,052 |
| Durata totale del carico | ms | 3,522 → 3,469 | 0.986× [0.973, 0.987] | 4,800 → 4,752 | 0.992× [0.990, 0.993] | 1,021 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 20,833 → 19,625 | 0.945× [0.809, 0.995] | 24,708 → 24,062 | 0.974× [0.901, 1.024] | 3,625 |
| Lettura completata · P95 | µs | 26,584 → 26,208 | 0.986× [0.971, 1.020] | 37,291 → 36,708 | 0.988× [0.965, 1.009] | 4,084 |
| Lettura completata · P99 | µs | 29,458 → 27,666 | 0.939× [0.918, 0.972] | 51,708 → 51,416 | 1.009× [0.992, 1.015] | 6,708 |
| Lettura completata · minimo dei campioni | µs | 0,833 → 0,916 | 1.100× [1.047, 1.150] | 0,875 → 0,916 | 1.001× [1.000, 1.100] | 3,417 |
| Lettura completata · massimo dei campioni | µs | 45,625 → 46,708 | 0.928× [0.922, 1.089] | 76 → 75,291 | 1.010× [0.962, 1.029] | 17,250 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| File principale | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| Picco RSS | MiB | 9,156 → 9,250 | 1.014× [1.009, 1.014] | 10,312 → 10,422 | 1.011× [1.008, 1.017] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,3088 → 1,3205 | 1.007× [1.003, 1.044] | 1,2497 → 1,2334 | 0.986× [0.983, 1.009] | 1,3910 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 2.000] | 1 |
| CPU di sistema | µs | 525 → 531 | 1.015× [0.938, 1.015] | 460 → 465 | 1.011× [0.949, 1.017] | 318 |
| CPU totale | ms | 3,558 → 3,495 | 0.985× [0.969, 0.986] | 4,827 → 4,780 | 0.991× [0.989, 0.993] | 1,043 |
| CPU utente | ms | 3,033 → 2,966 | 0.980× [0.974, 0.981] | 4,356 → 4,293 | 0.991× [0.986, 0.996] | 0,727 |
| Occupazione CPU del processo | % | 101,03 → 100,76 | 0.999× [0.995, 0.999] | 100,56 → 100,59 | 0.999× [0.998, 1.001] | 102,09 |
| RSS corrente a fine telemetria | MiB | 9,062 → 9,156 | 1.014× [1.009, 1.014] | 10,219 → 10,328 | 1.011× [1.008, 1.017] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,604 → 4,571 | 0.993× [0.989, 1.016] | 5,988 → 5,855 | 0.978× [0.976, 0.998] | 1,427 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 12 → 14 | 1.167× [1.154, 1.167] | 20 → 21 | 1.050× [0.913, 1.053] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,156 → 9,250 | 1.014× [1.009, 1.014] | 10,312 → 10,422 | 1.011× [1.008, 1.017] | 6,875 |
| Intervallo wall della telemetria | ms | 3,522 → 3,469 | 0.986× [0.973, 0.987] | 4,800 → 4,752 | 0.992× [0.990, 0.993] | 1,021 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 10,791 |
| Operazioni completate (totale) | op/s | 133.287,03 → 135.702,51 | 1.022× [1.010, 1.033] | 102.924,92 → 103.314,33 | 1.005× [0.987, 1.006] | 324.195,91 |
| Letture completate | op/s | 133.287,03 → 135.702,51 | 1.022× [1.010, 1.033] | 102.924,92 → 103.314,33 | 1.005× [0.987, 1.006] | 324.195,91 |
| Lettura completata · frequenza di servizio | op/s | 67.920,99 → 69.360,41 | 1.028× [1.011, 1.033] | 52.370,14 → 52.311,46 | 1.005× [0.990, 1.005] | 174.798,02 |
| Preparazione | ms | 28,084 → 27,276 | 0.981× [0.767, 1.025] | 54,346 → 42,752 | 0.807× [0.774, 0.845] | 17,552 |
| Durata totale del carico | ms | 3,841 → 3,773 | 0.978× [0.968, 0.990] | 4,974 → 4,956 | 0.995× [0.994, 1.013] | 1,579 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 26,458 → 25,874 | 0.986× [0.958, 0.992] | 34,624 → 34,438 | 0.998× [0.979, 1.002] | 4,209 |
| Lettura completata · P95 | µs | 28,542 → 27,875 | 0.972× [0.964, 0.985] | 37,291 → 36,625 | 0.993× [0.975, 1.003] | 11,833 |
| Lettura completata · P99 | µs | 35,042 → 30,292 | 0.857× [0.739, 1.141] | 52,167 → 50,167 | 0.995× [0.859, 0.995] | 14,708 |
| Lettura completata · minimo dei campioni | µs | 0,833 → 0,917 | 1.100× [1.048, 1.150] | 0,875 → 0,917 | 1.095× [1.048, 1.100] | 2,458 |
| Lettura completata · massimo dei campioni | µs | 88,084 → 91,875 | 0.986× [0.981, 1.043] | 119,916 → 122,084 | 1.032× [0.996, 1.082] | 31,708 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| File principale | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| Picco RSS | MiB | 9,344 → 9,438 | 1.010× [1.007, 1.012] | 10,578 → 10,672 | 1.012× [1.004, 1.015] | 7 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,4392 → 2,4558 | 1.007× [0.993, 1.022] | 2,4102 → 2,4106 | 0.995× [0.994, 1.016] | 1,9887 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 4 → 4 | 1.000× [0.800, 1.250] | 4 → 4 | 1.000× [0.500, 1.000] | 114 |
| CPU di sistema | ms | 1,424 → 1,390 | 0.976× [0.955, 1.004] | 1,063 → 1,100 | 1.035× [0.990, 1.060] | 1,011 |
| CPU totale | ms | 7,641 → 7,496 | 0.972× [0.971, 0.990] | 9,904 → 9,908 | 0.997× [0.995, 1.010] | 2,925 |
| CPU utente | ms | 6,223 → 6,116 | 0.975× [0.971, 0.987] | 8,841 → 8,834 | 0.997× [0.990, 1.004] | 1,905 |
| Occupazione CPU del processo | % | 199,41 → 199,47 | 1.000× [0.993, 1.004] | 198,90 → 198,76 | 0.999× [0.997, 1.002] | 185,21 |
| RSS corrente a fine telemetria | MiB | 9,141 → 9,234 | 1.010× [1.007, 1.012] | 10,375 → 10,469 | 1.012× [1.005, 1.015] | 6,969 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,347 → 9,256 | 0.989× [0.971, 0.997] | 11,990 → 11,989 | 1.008× [0.990, 1.010] | 3,141 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 24 → 24 | 1.000× [0.960, 1.130] | 35 → 38 | 1.086× [1.029, 1.139] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,344 → 9,438 | 1.010× [1.007, 1.012] | 10,578 → 10,672 | 1.012× [1.004, 1.015] | 7 |
| Intervallo wall della telemetria | ms | 3,841 → 3,773 | 0.978× [0.968, 0.990] | 4,974 → 4,956 | 0.995× [0.994, 1.013] | 1,579 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,958 |
| Operazioni completate (totale) | op/s | 248.974,26 → 251.651,15 | 1.013× [0.967, 1.060] | 188.513,98 → 193.556,02 | 1.003× [0.898, 1.174] | 423.381,05 |
| Letture completate | op/s | 248.974,26 → 251.651,15 | 1.013× [0.967, 1.060] | 188.513,98 → 193.556,02 | 1.003× [0.898, 1.174] | 423.381,05 |
| Lettura completata · frequenza di servizio | op/s | 64.048,63 → 64.280,21 | 1.013× [0.997, 1.023] | 49.254,03 → 49.715,68 | 1.003× [0.954, 1.065] | 112.598,76 |
| Preparazione | ms | 30,052 → 26,689 | 0.880× [0.877, 0.947] | 54,465 → 45,868 | 0.878× [0.808, 0.941] | 18,387 |
| Durata totale del carico | ms | 4,113 → 4,069 | 0.988× [0.943, 1.035] | 5,432 → 5,290 | 0.997× [0.852, 1.114] | 2,419 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 27,479 → 27,083 | 0.987× [0.977, 0.988] | 35,333 → 35 | 0.989× [0.958, 1.016] | 7,084 |
| Lettura completata · P95 | µs | 29,750 → 29,292 | 0.984× [0.968, 0.985] | 40,208 → 40,417 | 1.003× [0.796, 1.248] | 20,292 |
| Lettura completata · P99 | µs | 41,500 → 40,083 | 0.966× [0.858, 0.973] | 80 → 70,875 | 0.991× [0.783, 1.044] | 27,750 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,958 | 1.046× [0.958, 1.047] | 0,916 → 0,958 | 1.045× [0.955, 1.143] | 2,416 |
| Lettura completata · massimo dei campioni | µs | 100,125 → 101,209 | 1.102× [1.011, 1.300] | 138,083 → 134,291 | 0.935× [0.921, 1.668] | 51,750 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| File principale | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| Picco RSS | MiB | 9,656 → 9,766 | 1.008× [1.006, 1.011] | 11,156 → 11,266 | 1.007× [1.007, 1.011] | 7,422 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,7553 → 4,6000 | 0.967× [0.939, 1.006] | 4,6125 → 4,5237 | 0.966× [0.892, 1.158] | 3,4025 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 20 → 16 | 1.167× [0.444, 1.950] | 25 → 22 | 1.188× [0.171, 7.080] | 628 |
| CPU di sistema | ms | 3,269 → 3,378 | 0.999× [0.951, 1.033] | 2,563 → 2,576 | 0.992× [0.837, 1.192] | 3,519 |
| CPU totale | ms | 16,209 → 16,118 | 0.986× [0.983, 0.998] | 20,964 → 20,791 | 0.997× [0.957, 1.021] | 7,702 |
| CPU utente | ms | 12,806 → 12,707 | 0.989× [0.983, 0.992] | 18,401 → 18,215 | 0.997× [0.977, 0.998] | 4,197 |
| Occupazione CPU del processo | % | 394,10 → 396,10 | 0.999× [0.964, 1.042] | 385,94 → 392,50 | 1.001× [0.917, 1.123] | 317,52 |
| RSS corrente a fine telemetria | MiB | 9,234 → 9,344 | 1.008× [1.007, 1.012] | 10,734 → 10,844 | 1.007× [1.007, 1.012] | 7,359 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,558 → 19,192 | 0.993× [0.885, 1.001] | 25,055 → 24,889 | 0.987× [0.963, 0.993] | 8,277 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 39 → 47 | 1.205× [1.103, 1.231] | 70 → 73 | 1.043× [1.029, 1.119] | 22 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,656 → 9,766 | 1.008× [1.006, 1.011] | 11,156 → 11,266 | 1.007× [1.007, 1.011] | 7,422 |
| Intervallo wall della telemetria | ms | 4,113 → 4,069 | 0.988× [0.943, 1.035] | 5,432 → 5,290 | 0.997× [0.852, 1.114] | 2,419 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11 |
| Operazioni completate (totale) | op/s | 316.827,57 → 319.941,66 | 1.000× [0.987, 1.023] | 276.635,26 → 273.066,67 | 1.003× [0.980, 1.009] | 357.012,12 |
| Letture completate | op/s | 316.827,57 → 319.941,66 | 1.000× [0.987, 1.023] | 276.635,26 → 273.066,67 | 1.003× [0.980, 1.009] | 357.012,12 |
| Lettura completata · frequenza di servizio | op/s | 41.389,12 → 41.781,18 | 1.012× [0.966, 1.021] | 36.275,18 → 35.823,27 | 0.982× [0.976, 1.004] | 48.112,15 |
| Preparazione | ms | 29,298 → 27,575 | 0.968× [0.927, 0.992] | 54,217 → 46,211 | 0.850× [0.836, 0.909] | 18,778 |
| Durata totale del carico | ms | 6,464 → 6,401 | 1.000× [0.978, 1.013] | 7,403 → 7,500 | 0.997× [0.991, 1.020] | 5,736 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 33,042 → 32,542 | 0.981× [0.976, 1.005] | 39,188 → 39,083 | 1.001× [0.993, 1.009] | 15,292 |
| Lettura completata · P95 | µs | 53,041 → 52,625 | 0.985× [0.983, 1.072] | 62,042 → 61,625 | 1.007× [0.977, 1.036] | 59,041 |
| Lettura completata · P99 | µs | 68,583 → 70,959 | 1.028× [1.002, 1.113] | 101,625 → 95,791 | 0.994× [0.915, 1.001] | 83,750 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 1,041 | 1.044× [0.925, 1.130] | 1 → 1,166 | 1.166× [0.960, 1.216] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 190,208 → 184,042 | 1.038× [0.906, 1.063] | 223,292 → 232,125 | 1.019× [0.971, 1.051] | 158,542 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| File principale | MiB | 1,062 → 0,922 | 0.868× [0.868, 0.868] | 2,266 → 2,125 | 0.938× [0.938, 0.938] | 0,121 |
| Picco RSS | MiB | 10,375 → 10,469 | 1.008× [1.003, 1.014] | 12,453 → 12,516 | 1.005× [1.000, 1.015] | 8,203 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 5,5099 → 5,5392 | 1.000× [0.997, 1.014] | 5,7652 → 5,7626 | 1.011× [0.990, 1.011] | 3,2730 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 721 → 705 | 0.978× [0.864, 1.133] | 529 → 536 | 1.013× [0.994, 1.102] | 1.823 |
| CPU di sistema | ms | 14,389 → 14,290 | 0.988× [0.979, 1.067] | 11,186 → 11,266 | 1.028× [0.964, 1.043] | 22,557 |
| CPU totale | ms | 47,164 → 47,126 | 0.990× [0.989, 1.017] | 55,348 → 55,590 | 1.018× [0.997, 1.024] | 34,558 |
| CPU utente | ms | 32,948 → 32,816 | 0.994× [0.989, 0.996] | 43,891 → 44,324 | 1.015× [1.005, 1.019] | 12,202 |
| Occupazione CPU del processo | % | 727,39 → 734,36 | 1.005× [0.989, 1.012] | 743,11 → 751,72 | 1.005× [0.997, 1.027] | 609,38 |
| RSS corrente a fine telemetria | MiB | 9,516 → 9,609 | 1.008× [1.003, 1.015] | 11,594 → 11,656 | 1.005× [1.000, 1.016] | 8,062 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 35,617 → 35,457 | 1.000× [0.992, 1.010] | 42,681 → 42,954 | 1.007× [1.002, 1.010] | 18,864 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 87 → 85 | 0.977× [0.932, 1.049] | 147 → 150 | 1.020× [0.885, 1.064] | 49 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,375 → 10,469 | 1.008× [1.003, 1.014] | 12,453 → 12,516 | 1.005× [1.000, 1.015] | 8,203 |
| Intervallo wall della telemetria | ms | 6,464 → 6,401 | 1.000× [0.978, 1.013] | 7,403 → 7,500 | 0.997× [0.991, 1.020] | 5,736 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,147 |
| Operazioni completate (totale) | op/s | 126,59 → 176,49 | 1.390× [1.340, 1.406] | 123,42 → 169,90 | 1.400× [1.280, 1.419] | 509,07 |
| Operazioni completate, checkpoint finale incluso | op/s | 126,59 → 176,49 | 1.390× [1.340, 1.406] | 123,42 → 169,90 | 1.400× [1.280, 1.419] | 493,15 |
| Scritture completate, checkpoint finale incluso | op/s | 63,29 → 88,24 | 1.390× [1.340, 1.406] | 61,71 → 84,95 | 1.400× [1.280, 1.419] | 246,58 |
| Letture completate | op/s | 63,29 → 88,24 | 1.390× [1.340, 1.406] | 61,71 → 84,95 | 1.400× [1.280, 1.419] | 254,53 |
| Lettura completata · frequenza di servizio | op/s | 42.972,05 → 38.287,13 | 0.891× [0.833, 1.301] | 28.885,25 → 33.923,78 | 1.029× [0.854, 1.403] | 162.991,71 |
| Preparazione | ms | 32,639 → 30,522 | 0.949× [0.755, 0.953] | 59,154 → 51,147 | 0.823× [0.795, 1.044] | 22,444 |
| Durata totale del carico | ms | 505,579 → 362,627 | 0.719× [0.711, 0.746] | 518,555 → 376,698 | 0.714× [0.705, 0.781] | 125,720 |
| Scritture completate | op/s | 63,29 → 88,24 | 1.390× [1.340, 1.406] | 61,71 → 84,95 | 1.400× [1.280, 1.419] | 254,53 |
| Scrittura completata · frequenza di servizio | op/s | 63,30 → 88,26 | 1.390× [1.340, 1.406] | 61,72 → 84,97 | 1.400× [1.281, 1.419] | 254,60 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 25,792 → 28,688 | 1.119× [0.888, 1.131] | 40,688 → 33,875 | 0.967× [0.710, 1.171] | 4,666 |
| Lettura completata · P95 | µs | 53,417 → 54,250 | 0.946× [0.708, 1.171] | 94,208 → 81,292 | 0.966× [0.783, 1.115] | 11,625 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 1,167 | 1.261× [0.788, 1.273] | 1,125 → 1,084 | 1.084× [0.735, 1.333] | 4,208 |
| Lettura completata · massimo dei campioni | µs | 236,208 → 292,417 | 1.252× [0.820, 1.259] | 323,209 → 294,291 | 1.007× [0.707, 1.167] | 31,834 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,976 → 11,087 | 0.733× [0.694, 0.747] | 16,001 → 11,923 | 0.736× [0.689, 0.750] | 3,984 |
| Scrittura completata · P95 | ms | 18,011 → 12,928 | 0.719× [0.647, 0.843] | 17,031 → 13,930 | 0.818× [0.728, 0.826] | 4,041 |
| Scrittura completata · minimo dei campioni | ms | 13,907 → 9,076 | 0.664× [0.653, 0.720] | 13,841 → 9,940 | 0.664× [0.633, 0.824] | 2,903 |
| Scrittura completata · massimo dei campioni | ms | 18,043 → 13,075 | 0.725× [0.589, 1.045] | 19,952 → 17,108 | 0.857× [0.650, 1.048] | 7,711 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| File principale | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| Picco RSS | MiB | 9,656 → 9,797 | 1.008× [1.008, 1.030] | 10,750 → 10,938 | 1.017× [1.012, 1.017] | 6,969 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,937 | 0.972× [0.972, 0.972] | 1,543 → 1,488 | 0.964× [0.964, 0.964] | 3,645 |
| Potenza media attribuita | W | 0,0156 → 0,0190 | 1.221× [0.837, 2.402] | 0,0110 → 0,0217 | 1.985× [1.096, 2.511] | 0,0227 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 580 → 446 | 0.755× [0.722, 0.821] | 565 → 458 | 0.811× [0.688, 0.814] | 150 |
| CPU di sistema | ms | 24,051 → 24,724 | 1.048× [0.641, 1.073] | 32,606 → 26,022 | 0.797× [0.797, 0.895] | 4,795 |
| CPU totale | ms | 36,418 → 35,858 | 0.985× [0.664, 1.116] | 46,746 → 39,452 | 0.844× [0.819, 0.871] | 5,732 |
| CPU utente | ms | 12,367 → 10,653 | 0.861× [0.719, 1.200] | 15,190 → 13,284 | 0.866× [0.738, 1.051] | 0,937 |
| Occupazione CPU del processo | % | 7,00 → 9,23 | 1.319× [0.924, 1.569] | 9,25 → 10,59 | 1.162× [1.081, 1.219] | 4,53 |
| RSS corrente a fine telemetria | MiB | 9,500 → 9,641 | 1.008× [1.008, 1.030] | 10,594 → 10,781 | 1.018× [1.012, 1.018] | 6,922 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 16,071 → 21,027 | 1.305× [1.258, 1.320] | 15,669 → 20,242 | 1.314× [1.202, 1.331] | 3,511 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,974 → 7,384 | 0.911× [0.595, 1.728] | 5,679 → 7,946 | 1.399× [0.783, 1.961] | 2,855 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 50 → 53 | 0.964× [0.860, 1.227] | 53 → 58 | 1.094× [0.891, 1.452] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,656 → 9,797 | 1.008× [1.008, 1.030] | 10,750 → 10,938 | 1.017× [1.012, 1.017] | 6,969 |
| Intervallo wall della telemetria | ms | 505,579 → 362,627 | 0.719× [0.711, 0.746] | 518,555 → 376,698 | 0.714× [0.705, 0.781] | 125,720 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,310 |
| Operazioni completate (totale) | op/s | 257,28 → 332,84 | 1.296× [1.294, 1.343] | 257,78 → 329,41 | 1.275× [1.268, 1.445] | 1.012,74 |
| Operazioni completate, checkpoint finale incluso | op/s | 257,28 → 332,84 | 1.296× [1.294, 1.343] | 257,78 → 329,41 | 1.275× [1.268, 1.445] | 980,60 |
| Scritture completate, checkpoint finale incluso | op/s | 64,32 → 83,21 | 1.296× [1.294, 1.343] | 64,45 → 82,35 | 1.275× [1.268, 1.445] | 245,15 |
| Letture completate | op/s | 192,96 → 249,63 | 1.296× [1.294, 1.343] | 193,34 → 247,06 | 1.275× [1.268, 1.445] | 759,55 |
| Lettura completata · frequenza di servizio | op/s | 31.309,09 → 36.569,13 | 1.229× [0.867, 1.394] | 28.191,41 → 28.643,89 | 1.019× [1.002, 1.141] | 91.053,17 |
| Preparazione | ms | 34,669 → 29,230 | 0.879× [0.823, 0.930] | 55,042 → 49,176 | 0.871× [0.859, 0.894] | 25,088 |
| Durata totale del carico | ms | 497,506 → 384,573 | 0.772× [0.745, 0.773] | 496,542 → 388,569 | 0.784× [0.692, 0.789] | 126,390 |
| Scritture completate | op/s | 64,32 → 83,21 | 1.296× [1.294, 1.343] | 64,45 → 82,35 | 1.275× [1.268, 1.445] | 253,18 |
| Scrittura completata · frequenza di servizio | op/s | 64,33 → 83,22 | 1.296× [1.294, 1.343] | 64,46 → 82,37 | 1.275× [1.268, 1.445] | 253,40 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 32,125 → 27,188 | 0.969× [0.712, 1.147] | 36,229 → 35,250 | 0.973× [0.861, 0.985] | 7,126 |
| Lettura completata · P95 | µs | 98,792 → 91,875 | 0.930× [0.355, 1.621] | 167,584 → 129,875 | 0.720× [0.540, 1.753] | 35,083 |
| Lettura completata · minimo dei campioni | µs | 1,042 → 1,041 | 1.000× [0.833, 1.320] | 1 → 0,958 | 0.958× [0.852, 1.047] | 3,042 |
| Lettura completata · massimo dei campioni | µs | 336,292 → 405,875 | 0.937× [0.737, 1.639] | 465,500 → 472,333 | 1.015× [0.871, 1.176] | 45,625 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,651 → 11,928 | 0.762× [0.707, 0.794] | 15,059 → 11,954 | 0.794× [0.692, 0.799] | 3,970 |
| Scrittura completata · P95 | ms | 16,996 → 14,012 | 0.767× [0.761, 0.874] | 16,996 → 13,004 | 0.767× [0.651, 0.995] | 6,014 |
| Scrittura completata · minimo dei campioni | ms | 13,841 → 9,966 | 0.743× [0.720, 0.756] | 14,045 → 10,648 | 0.733× [0.599, 0.907] | 1,745 |
| Scrittura completata · massimo dei campioni | ms | 18,028 → 18,698 | 0.827× [0.778, 1.059] | 17,017 → 14,933 | 0.771× [0.625, 1.065] | 8,038 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| File principale | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| Picco RSS | MiB | 9,922 → 9,906 | 1.000× [0.994, 1.006] | 11,188 → 11,297 | 1.011× [1.003, 1.013] | 7,266 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,937 | 0.972× [0.972, 0.972] | 1,543 → 1,488 | 0.964× [0.964, 0.964] | 3,645 |
| Potenza media attribuita | W | 0,0148 → 0,0184 | 1.227× [0.980, 1.556] | 0,0151 → 0,0260 | 1.332× [1.084, 2.573] | 0,0193 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 570 → 460 | 0.777× [0.727, 0.842] | 568 → 458 | 0.784× [0.780, 0.806] | 219 |
| CPU di sistema | ms | 29,276 → 25,366 | 0.849× [0.818, 1.388] | 25,847 → 21,956 | 0.899× [0.599, 0.941] | 7,304 |
| CPU totale | ms | 44,240 → 39,938 | 0.903× [0.846, 1.314] | 41,511 → 34,669 | 0.929× [0.617, 0.951] | 8,985 |
| CPU utente | ms | 14,378 → 14,572 | 1.013× [0.895, 1.182] | 15,664 → 12,713 | 0.967× [0.649, 0.986] | 1,522 |
| Occupazione CPU del processo | % | 8,31 → 10,07 | 1.212× [1.094, 1.703] | 8,36 → 9,59 | 1.206× [0.786, 1.343] | 6,83 |
| RSS corrente a fine telemetria | MiB | 9,656 → 9,719 | 1.006× [0.994, 1.011] | 11 → 11,109 | 1.011× [1.003, 1.013] | 7,188 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 16,331 → 19,827 | 1.216× [1.214, 1.260] | 16,363 → 19,623 | 1.197× [1.190, 1.356] | 3,492 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 7,880 → 7,202 | 0.914× [0.756, 1.203] | 7,508 → 9,383 | 1.051× [0.750, 2.017] | 2,460 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 70 → 69 | 0.986× [0.892, 1.246] | 91 → 90 | 0.989× [0.967, 1.145] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,922 → 9,906 | 1.000× [0.994, 1.006] | 11,188 → 11,297 | 1.011× [1.003, 1.013] | 7,266 |
| Intervallo wall della telemetria | ms | 497,506 → 384,573 | 0.772× [0.745, 0.773] | 496,542 → 388,569 | 0.784× [0.692, 0.789] | 126,390 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 5,186 |
| Operazioni completate (totale) | op/s | 460,05 → 687,24 | 1.444× [1.371, 1.601] | 492,72 → 650,23 | 1.320× [1.287, 1.352] | 1.912,80 |
| Operazioni completate, checkpoint finale incluso | op/s | 460,05 → 687,24 | 1.444× [1.371, 1.601] | 492,72 → 650,23 | 1.320× [1.287, 1.352] | 1.841,44 |
| Scritture completate, checkpoint finale incluso | op/s | 57,51 → 85,91 | 1.444× [1.371, 1.601] | 61,59 → 81,28 | 1.320× [1.287, 1.352] | 230,18 |
| Letture completate | op/s | 402,54 → 601,34 | 1.444× [1.371, 1.601] | 431,13 → 568,95 | 1.320× [1.287, 1.352] | 1.673,70 |
| Lettura completata · frequenza di servizio | op/s | 21.196,14 → 20.639,22 | 0.979× [0.949, 1.085] | 17.873,76 → 19.055,13 | 1.071× [1.066, 1.082] | 44.328,22 |
| Preparazione | ms | 34,263 → 30,323 | 0.874× [0.817, 0.918] | 61,051 → 50,635 | 0.776× [0.770, 0.892] | 20,980 |
| Durata totale del carico | ms | 556,467 → 372,503 | 0.693× [0.625, 0.730] | 519,566 → 393,707 | 0.758× [0.740, 0.777] | 133,836 |
| Scritture completate | op/s | 57,51 → 85,91 | 1.444× [1.371, 1.601] | 61,59 → 81,28 | 1.320× [1.287, 1.352] | 239,10 |
| Scrittura completata · frequenza di servizio | op/s | 57,52 → 85,94 | 1.444× [1.371, 1.601] | 61,61 → 81,31 | 1.320× [1.287, 1.352] | 239,31 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 39,750 → 38,584 | 0.971× [0.907, 1.103] | 44,833 → 38,729 | 0.875× [0.849, 0.911] | 11,542 |
| Lettura completata · P95 | µs | 127,250 → 126,916 | 0.792× [0.699, 1.116] | 158,583 → 159,792 | 0.970× [0.693, 1.008] | 74,875 |
| Lettura completata · P99 | µs | 544,333 → 586,292 | 0.979× [0.679, 1.196] | 676,834 → 643,125 | 0.967× [0.913, 1.000] | 125,083 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,458 | 1.066× [0.972, 1.249] | 1,167 → 1,167 | 1.000× [0.823, 1.037] | 2,708 |
| Lettura completata · massimo dei campioni | µs | 576,084 → 617,792 | 1.086× [0.820, 1.160] | 715,916 → 687,167 | 0.922× [0.910, 0.960] | 174,208 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 17,132 → 11,086 | 0.672× [0.641, 0.694] | 15,990 → 11,999 | 0.750× [0.740, 0.759] | 4,006 |
| Scrittura completata · P95 | ms | 19,020 → 13,280 | 0.699× [0.631, 0.702] | 19,100 → 15,029 | 0.765× [0.750, 0.943] | 7,614 |
| Scrittura completata · minimo dei campioni | ms | 14,277 → 9,979 | 0.700× [0.662, 0.806] | 13,951 → 9,587 | 0.686× [0.672, 0.721] | 2,974 |
| Scrittura completata · massimo dei campioni | ms | 19,975 → 14,043 | 0.705× [0.608, 0.890] | 19,900 → 18,029 | 0.906× [0.821, 1.015] | 11,022 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| File principale | MiB | 4,078 → 3,938 | 0.966× [0.966, 0.966] | 5,266 → 5,125 | 0.973× [0.973, 0.973] | 0,121 |
| Picco RSS | MiB | 10,391 → 10,516 | 1.008× [0.999, 1.017] | 12,281 → 12,344 | 1.006× [1.001, 1.018] | 7,766 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,937 | 0.972× [0.972, 0.972] | 1,543 → 1,488 | 0.964× [0.964, 0.964] | 3,645 |
| Potenza media attribuita | W | 0,0187 → 0,0318 | 1.841× [1.515, 1.894] | 0,0229 → 0,0390 | 1.543× [1.374, 2.082] | 0,0366 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 708 → 582 | 0.822× [0.769, 0.904] | 717 → 589 | 0.854× [0.753, 0.893] | 322 |
| CPU di sistema | ms | 56,630 → 29,978 | 0.761× [0.424, 0.881] | 34,032 → 27,244 | 0.794× [0.757, 0.801] | 9,893 |
| CPU totale | ms | 80,258 → 46,210 | 0.790× [0.457, 0.863] | 53,622 → 45,178 | 0.774× [0.765, 0.843] | 12,803 |
| CPU utente | ms | 23,585 → 16,232 | 0.833× [0.536, 0.862] | 20,231 → 17,718 | 0.816× [0.718, 0.915] | 2,910 |
| Occupazione CPU del processo | % | 14,42 → 12,41 | 1.141× [0.732, 1.183] | 10,60 → 11,48 | 1.034× [0.996, 1.112] | 9,57 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,859 | 1.011× [1.005, 1.021] | 11,656 → 11,734 | 1.001× [1.001, 1.018] | 7,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 8,125 → 7,625 | 0.938× [0.938, 0.938] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 14,601 → 20,470 | 1.355× [1.286, 1.503] | 15,638 → 19,367 | 1.238× [1.208, 1.268] | 3,298 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,425 → 11,861 | 1.183× [1.049, 1.343] | 11,893 → 16,234 | 1.199× [1.041, 1.541] | 4,892 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 104 → 105 | 1.105× [0.990, 1.106] | 152 → 155 | 1.020× [0.939, 1.087] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,391 → 10,516 | 1.008× [0.999, 1.017] | 12,281 → 12,344 | 1.006× [1.001, 1.018] | 7,766 |
| Intervallo wall della telemetria | ms | 556,467 → 372,503 | 0.693× [0.625, 0.730] | 519,566 → 393,707 | 0.758× [0.740, 0.777] | 133,836 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,656 |
| Operazioni completate (totale) | op/s | 122,93 → 170,93 | 1.390× [1.325, 1.433] | 124,60 → 170,03 | 1.358× [1.323, 1.399] | 523,79 |
| Operazioni completate, checkpoint finale incluso | op/s | 122,93 → 170,93 | 1.390× [1.325, 1.433] | 124,60 → 170,03 | 1.358× [1.323, 1.399] | 519,71 |
| Scritture completate, checkpoint finale incluso | op/s | 61,47 → 85,47 | 1.390× [1.325, 1.433] | 62,30 → 85,02 | 1.358× [1.323, 1.399] | 259,85 |
| Letture completate | op/s | 61,47 → 85,47 | 1.390× [1.325, 1.433] | 62,30 → 85,02 | 1.358× [1.323, 1.399] | 261,90 |
| Lettura completata · frequenza di servizio | op/s | 53.759,81 → 55.460,28 | 0.986× [0.903, 1.203] | 42.429,74 → 36.351,56 | 0.867× [0.857, 0.890] | 208.356,73 |
| Preparazione | ms | 28,304 → 22,143 | 0.783× [0.747, 0.792] | 46,484 → 37,586 | 0.805× [0.769, 1.054] | 15,099 |
| Durata totale del carico | s | 2,082 → 1,498 | 0.719× [0.698, 0.755] | 2,055 → 1,506 | 0.736× [0.715, 0.756] | 0,489 |
| Scritture completate | op/s | 61,47 → 85,47 | 1.390× [1.325, 1.433] | 62,30 → 85,02 | 1.358× [1.323, 1.399] | 261,90 |
| Scrittura completata · frequenza di servizio | op/s | 61,47 → 85,47 | 1.390× [1.325, 1.433] | 62,31 → 85,02 | 1.358× [1.323, 1.399] | 261,95 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 20,583 → 20,000 | 0.986× [0.767, 1.307] | 29,500 → 35,562 | 1.285× [1.045, 1.292] | 4,250 |
| Lettura completata · P95 | µs | 34,541 → 36,917 | 1.080× [0.739, 1.169] | 51,250 → 52,041 | 1.015× [1.014, 1.176] | 6,500 |
| Lettura completata · P99 | µs | 66,625 → 96,750 | 1.421× [1.372, 1.896] | 93,958 → 105,167 | 1.119× [0.964, 1.769] | 11,875 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,250 | 0.966× [0.857, 1.035] | 1,250 → 1,375 | 1.300× [0.943, 1.501] | 3,959 |
| Lettura completata · massimo dei campioni | µs | 331,917 → 252,625 | 0.730× [0.632, 0.773] | 341,250 → 383,125 | 1.016× [0.817, 1.123] | 34 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 16,013 → 11,911 | 0.743× [0.743, 0.751] | 15,994 → 11,975 | 0.748× [0.692, 0.756] | 3,979 |
| Scrittura completata · P95 | ms | 17,033 → 13,020 | 0.813× [0.652, 0.814] | 17,035 → 13,189 | 0.774× [0.723, 0.825] | 4,047 |
| Scrittura completata · P99 | ms | 19,141 → 14,435 | 0.754× [0.639, 0.875] | 20,040 → 17,021 | 0.849× [0.593, 0.994] | 5,051 |
| Scrittura completata · minimo dei campioni | ms | 13,963 → 9,133 | 0.689× [0.654, 0.712] | 13,904 → 9,550 | 0.687× [0.638, 0.719] | 2,919 |
| Scrittura completata · massimo dei campioni | ms | 22,994 → 15,159 | 0.658× [0.654, 0.815] | 22,938 → 18,677 | 0.854× [0.814, 0.867] | 7,678 |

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
| Spazio allocato dal filesystem | MiB | 12,625 → 13,047 | 1.033× [1.004, 1.054] | 13,078 → 13,031 | 0.996× [0.956, 1.061] | 0,020 |
| File principale | MiB | 12,281 → 12,266 | 0.999× [0.999, 0.999] | 12,547 → 12,531 | 0.999× [0.999, 0.999] | 0,020 |
| Picco RSS | MiB | 8,500 → 8,484 | 1.004× [0.998, 1.006] | 9 → 9,031 | 0.995× [0.991, 1.003] | 6,828 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,646 → 2,487 | 0.940× [0.940, 0.940] | 2,590 → 2,434 | 0.940× [0.940, 0.940] | 89,800 |
| Potenza media attribuita | W | 0,0098 → 0,0146 | 1.490× [0.808, 2.296] | 0,0100 → 0,0105 | 1.059× [0.720, 2.632] | 0,0084 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.278 → 1.739 | 0.763× [0.746, 0.778] | 2.293 → 1.770 | 0.772× [0.766, 0.810] | 570 |
| CPU di sistema | ms | 107,396 → 90,898 | 0.846× [0.625, 0.870] | 108,165 → 101,911 | 0.939× [0.903, 1.019] | 29,051 |
| CPU totale | ms | 167,995 → 144,104 | 0.850× [0.716, 0.912] | 162,014 → 157,915 | 0.975× [0.907, 1.045] | 32,970 |
| CPU utente | ms | 60,599 → 54,591 | 0.950× [0.857, 0.989] | 55,663 → 60,228 | 1.093× [0.849, 1.118] | 3,919 |
| Occupazione CPU del processo | % | 8,46 → 9,62 | 1.126× [1.026, 1.267] | 7,89 → 10,75 | 1.364× [1.201, 1.419] | 6,75 |
| RSS corrente a fine telemetria | MiB | 8,344 → 8,328 | 1.004× [0.998, 1.006] | 8,844 → 8,875 | 0.995× [0.991, 1.004] | 6,781 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 32,500 → 30,500 | 0.938× [0.938, 0.938] | 32,500 → 30,500 | 0.938× [0.938, 0.938] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 15,607 → 20,365 | 1.305× [1.243, 1.345] | 15,819 → 20,258 | 1.275× [1.242, 1.313] | 3,589 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,422 → 21,885 | 1.072× [0.564, 1.733] | 20,796 → 16,213 | 0.780× [0.514, 1.989] | 3,940 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 59 → 58 | 0.935× [0.932, 0.983] | 59 → 60 | 1.033× [0.780, 1.200] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,500 → 8,484 | 1.004× [0.998, 1.006] | 9 → 9,031 | 0.995× [0.991, 1.003] | 6,828 |
| Intervallo wall della telemetria | s | 2,082 → 1,498 | 0.719× [0.698, 0.755] | 2,055 → 1,506 | 0.736× [0.715, 0.756] | 0,489 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 16,090 → 13,289 | 0.814× [0.755, 0.860] | 16,366 → 12,310 | 0.797× [0.684, 0.814] | 7,543 |
| Commit | ms | 16,090 → 13,289 | 0.814× [0.755, 0.860] | 16,366 → 12,310 | 0.797× [0.684, 0.814] | 3,618 |
| Caricamento con tutte le fasi previste | ms | 17,016 → 14,041 | 0.823× [0.762, 0.866] | 33,047 → 24,147 | 0.776× [0.700, 0.878] | 8,049 |
| Righe, tutte le fasi previste | righe/s | 58.767,9 → 71.218,9 | 1.215× [1.154, 1.312] | 30.260,0 → 41.413,4 | 1.288× [1.139, 1.429] | 124.234,5 |
| Consolidamento | ms | — | — | 15,919 → 11,080 | 0.741× [0.696, 0.937] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 287.059,36 → 361.480,62 | 1.267× [0.880, 1.690] | 248.942,00 → 239.028,59 | 0.960× [0.880, 1.157] | 259.740,26 |
| Caricamento durevole | ms | 17,016 → 14,041 | 0.823× [0.762, 0.866] | 17,128 → 13,091 | 0.809× [0.703, 0.824] | 8,049 |
| Righe durevoli | righe/s | 58.767,9 → 71.218,9 | 1.215× [1.154, 1.312] | 58.384,9 → 76.388,8 | 1.236× [1.214, 1.422] | 124.234,5 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 37.807,18 → 46.224,82 | 1.223× [0.843, 1.432] | 37.209,03 → 42.105,26 | 1.132× [0.956, 1.135] | 55.684,25 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 284.997,72 → 325.182,10 | 1.058× [0.981, 1.328] | 284.365,58 → 290.562,53 | 1.022× [0.915, 1.318] | 28.707,91 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 206.893,70 → 193.550,88 | 0.906× [0.812, 1.258] | 225.144,09 → 154.635,99 | 0.689× [0.626, 0.859] | 7.533,42 |
| Caricamento SQL | µs | 771,958 → 780,416 | 0.990× [0.897, 1.011] | 751,417 → 785,375 | 1.060× [1.026, 1.124] | 500,500 |
| Righe caricate | righe/s | 1.295.407,3 → 1.281.367,9 | 1.010× [0.989, 1.115] | 1.330.819,0 → 1.273.277,1 | 0.943× [0.889, 0.974] | 1.998.002,0 |
| Apertura e DDL | ms | 23,748 → 19,986 | 0.819× [0.792, 0.878] | 23,760 → 19,305 | 0.798× [0.693, 0.878] | 9,819 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 468.735,35 → 519.372,60 | 1.000× [0.898, 1.350] | 379.794,91 → 412.371,13 | 1.086× [0.900, 1.119] | 193.550,88 |
| Riapertura | µs | 255,959 → 226,417 | 0.885× [0.708, 0.940] | 250,541 → 252,666 | 1.019× [0.966, 1.031] | 649,250 |
| Transazione con rollback | µs | 46,250 → 39,791 | 0.788× [0.754, 1.098] | 41,500 → 45,584 | 1.099× [0.985, 1.131] | 15,083 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 65.429,61 → 88.956,89 | 1.360× [1.303, 1.660] | 76.774,25 → 77.819,80 | 1.014× [0.999, 1.029] | 32.876,57 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 75,459 → 61,542 | 0.770× [0.712, 0.983] | 68,209 → 71,958 | 1.055× [0.834, 1.148] | 15,542 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 2,625 → 1,250 | 0.789× [0.296, 1.286] | 3,458 → 1,583 | 0.530× [0.458, 0.949] | 3,458 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,167 → 1 | 0.821× [0.667, 1.083] | 1,458 → 1,291 | 0.931× [0.794, 1.000] | 3,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,083 → 7,542 | 0.830× [0.718, 1.000] | 9,209 → 10,041 | 1.131× [0.995, 1.362] | 5,250 |
| Equi-JOIN · prima chiamata | µs | 84,875 → 72,333 | 0.852× [0.749, 0.987] | 77,250 → 85,041 | 1.082× [1.018, 1.267] | 39,958 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 24,833 → 20,541 | 0.856× [0.727, 1.146] | 26,167 → 21,917 | 0.912× [0.836, 0.978] | 17,292 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 17,417 → 13,209 | 0.763× [0.695, 0.849] | 16,833 → 15,750 | 0.936× [0.824, 0.945] | 16,042 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 44,917 → 37,542 | 0.836× [0.690, 1.657] | 42,792 → 43,084 | 0.983× [0.964, 1.278] | 21,958 |
| SUM filtrata · prima chiamata | µs | 131,291 → 105,125 | 0.789× [0.733, 0.962] | 144,084 → 137,250 | 0.985× [0.919, 1.138] | 45,334 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 2,209 → 1,792 | 0.811× [0.782, 0.977] | 1,958 → 2,209 | 1.128× [0.902, 1.282] | 34,209 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,917 → 1,541 | 0.782× [0.739, 1.027] | 1,750 → 1,875 | 1.071× [1.071, 1.300] | 34 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,542 → 8,292 | 1.020× [0.816, 1.107] | 9,584 → 7,250 | 0.748× [0.737, 0.986] | 36,792 |
| GROUP BY COUNT · prima chiamata | µs | 234,208 → 198,542 | 0.840× [0.716, 0.991] | 248,083 → 261,042 | 1.052× [0.979, 1.262] | 156,750 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,542 → 3,625 | 1.050× [0.870, 1.494] | 3,292 → 3,875 | 1.165× [0.979, 1.480] | 130,959 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,166 → 2,958 | 0.934× [0.755, 1.029] | 3,125 → 3,417 | 1.097× [1.079, 1.280] | 129,125 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 10,334 → 10,625 | 0.882× [0.737, 1.109] | 9,083 → 13,250 | 1.381× [1.148, 1.595] | 139,792 |
| Ricerca puntuale · prima chiamata | µs | 59,584 → 50,167 | 0.825× [0.724, 0.966] | 86,500 → 89,834 | 1.063× [0.995, 1.068] | 9,833 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,333 → 1,209 | 0.936× [0.707, 0.938] | 1,500 → 1,542 | 1.121× [0.878, 1.222] | 4,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,125 | 0.900× [0.743, 0.926] | 1,375 → 1,375 | 1.034× [0.971, 1.121] | 3,958 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,167 → 4,667 | 1.047× [0.729, 1.274] | 4,958 → 6 | 1.168× [1.090, 1.231] | 7,750 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 79,333 → 72,083 | 0.881× [0.750, 1.091] | 112,375 → 127,541 | 1.191× [1.046, 1.317] | 41,750 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 14,375 → 9,375 | 0.672× [0.527, 0.904] | 12,750 → 10,667 | 0.841× [0.827, 0.865] | 30,625 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 10,042 → 8,333 | 0.780× [0.730, 1.061] | 9,542 → 10,208 | 1.027× [0.965, 1.070] | 26,459 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 28,584 → 17,583 | 0.566× [0.541, 0.898] | 18,750 → 19,875 | 0.975× [0.943, 1.318] | 33,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 336 → 320 | 0.952× [0.952, 0.952] | 608 → 592 | 0.974× [0.974, 0.974] | 20 |
| Picco RSS, commit | MiB | 7,484 → 7,562 | 1.008× [1.006, 1.010] | 7,484 → 7,516 | 1.004× [1.000, 1.008] | 6,609 |
| Picco RSS, consolidamento | MiB | — | — | 7,922 → 7,984 | 1.008× [1.004, 1.014] | — |
| Picco RSS, caricamento sql | MiB | 7,031 → 7,047 | 1.004× [1.002, 1.009] | 7 → 7,062 | 1.009× [0.998, 1.013] | 6,609 |
| File principale | KiB | 336 → 320 | 0.952× [0.952, 0.952] | 608 → 592 | 0.974× [0.974, 0.974] | 20 |
| File principale per riga | B/riga | 344,06 → 327,68 | 0.952× [0.952, 0.952] | 622,59 → 606,21 | 0.974× [0.974, 0.974] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,438 → 6,484 | 1.007× [1.005, 1.007] | 6,453 → 6,484 | 1.005× [1.005, 1.007] | 6,516 |
| Picco RSS | MiB | 8,359 → 8,484 | 1.017× [1.002, 1.017] | 8,812 → 8,906 | 1.009× [1.007, 1.018] | 6,906 |
| Picco RSS, riapertura | MiB | 8,359 → 8,484 | 1.017× [1.002, 1.017] | 8,812 → 8,891 | 1.007× [1.005, 1.018] | 6,906 |
| Picco RSS, transazione con rollback | MiB | 8,344 → 8,453 | 1.015× [1.004, 1.017] | 8,797 → 8,875 | 1.007× [1.005, 1.016] | 6,891 |
| RSS corrente | MiB | 8,359 → 8,484 | 1.017× [1.002, 1.017] | 8,812 → 8,906 | 1.009× [1.007, 1.018] | 6,891 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,226 → 2,138 | 0.960× [0.960, 0.960] | 2,296 → 2,223 | 0.968× [0.968, 0.968] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 31,915 → 29,184 | 0.914× [0.914, 0.914] | 59,563 → 56,149 | 0.943× [0.943, 0.943] | 6,144 |
| Potenza media attribuita | W | 0,2065 → 0,2551 | 1.231× [1.216, 1.310] | 0,1892 → 0,2294 | 1.195× [1.165, 1.364] | 0,4966 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 42 → 34 | 0.791× [0.786, 0.810] | 64 → 51 | 0.812× [0.769, 0.823] | 22 |
| CPU totale per riga logica del carico | ns/riga | 4.968 → 4.722 | 0.930× [0.844, 0.974] | 7.489 → 7.309 | 1.018× [0.975, 1.027] | 4.624 |
| CPU di sistema | ms | 3,231 → 3,106 | 0.958× [0.861, 0.961] | 4,914 → 4,765 | 0.991× [0.970, 0.997] | 2,278 |
| CPU totale | ms | 4,968 → 4,722 | 0.930× [0.844, 0.974] | 7,489 → 7,309 | 1.018× [0.975, 1.027] | 4,624 |
| CPU utente | ms | 1,750 → 1,616 | 0.878× [0.812, 0.999] | 2,575 → 2,585 | 1.073× [0.986, 1.084] | 2,335 |
| Occupazione CPU del processo | % | 11,58 → 13,57 | 1.131× [1.023, 1.178] | 12,73 → 15,69 | 1.232× [1.150, 1.451] | 22,70 |
| RSS corrente a fine telemetria | MiB | 8,359 → 8,484 | 1.017× [1.002, 1.017] | 8,812 → 8,906 | 1.009× [1.007, 1.018] | 6,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 0,730 → 0,668 | 0.914× [0.914, 0.914] | 1,363 → 1,285 | 0.943× [0.943, 0.943] | 0,141 |
| Velocità di scrittura attribuita | MiB/s | 17,200 → 19,064 | 1.108× [1.106, 1.113] | 23,578 → 27,581 | 1.140× [1.111, 1.333] | 6,944 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,725 → 8,880 | 1.018× [1.000, 1.081] | 10,916 → 10,691 | 0.988× [0.965, 0.988] | 10,023 |
| Energia attribuita per riga logica del carico | nJ/riga | 8.725,10 → 8.879,50 | 1.018× [1.000, 1.081] | 10.916,14 → 10.690,85 | 0.988× [0.965, 0.988] | 10.023,32 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 191 → 199 | 1.047× [1.005, 1.047] | 220 → 226 | 1.023× [1.018, 1.046] | 102 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,359 → 8,484 | 1.017× [1.002, 1.017] | 8,812 → 8,906 | 1.009× [1.007, 1.018] | 6,906 |
| Intervallo wall della telemetria | ms | 42,470 → 35,037 | 0.825× [0.822, 0.827] | 57,821 → 46,595 | 0.827× [0.707, 0.849] | 20,251 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 20,365 → 15,342 | 0.758× [0.749, 0.788] | 20,470 → 16,429 | 0.801× [0.766, 0.845] | 8,319 |
| Commit | ms | 20,365 → 15,342 | 0.758× [0.749, 0.788] | 20,470 → 16,429 | 0.801× [0.766, 0.845] | 3,354 |
| Caricamento con tutte le fasi previste | ms | 23,174 → 18,239 | 0.785× [0.783, 0.818] | 47,245 → 40,282 | 0.889× [0.796, 0.894] | 13,063 |
| Righe, tutte le fasi previste | righe/s | 431.509,5 → 548.275,7 | 1.273× [1.222, 1.278] | 211.660,7 → 248.252,1 | 1.125× [1.119, 1.256] | 765.545,3 |
| Consolidamento | ms | — | — | 23,985 → 21,013 | 0.913× [0.801, 0.959] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 297.017,94 → 287.075,85 | 0.898× [0.868, 1.067] | 286.418,06 → 291.987,85 | 1.032× [0.940, 1.037] | 202.020,20 |
| Caricamento durevole | ms | 23,174 → 18,239 | 0.785× [0.783, 0.818] | 23,260 → 19,243 | 0.827× [0.792, 0.864] | 13,063 |
| Righe durevoli | righe/s | 431.509,5 → 548.275,7 | 1.273× [1.222, 1.278] | 429.916,5 → 519.677,4 | 1.209× [1.157, 1.263] | 765.545,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.808,46 → 44.625,72 | 0.928× [0.903, 1.058] | 48.289,12 → 46.385,20 | 0.961× [0.944, 1.267] | 54.544,66 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 261.999,58 → 360.360,36 | 1.335× [1.009, 1.521] | 335.210,51 → 357.168,37 | 1.066× [1.013, 1.066] | 3.340,85 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 225.154,23 → 230.755,03 | 1.025× [0.950, 1.068] | 239.005,74 → 220.974,94 | 0.977× [0.925, 0.991] | 765,05 |
| Caricamento SQL | ms | 2,823 → 2,894 | 1.026× [0.978, 1.030] | 2,828 → 2,840 | 0.993× [0.992, 1.018] | 4,743 |
| Righe caricate | righe/s | 3.542.487,7 → 3.455.872,8 | 0.974× [0.971, 1.023] | 3.536.067,9 → 3.521.075,9 | 1.007× [0.982, 1.008] | 2.108.240,4 |
| Apertura e DDL | ms | 23,293 → 20,174 | 0.869× [0.866, 0.912] | 24,367 → 19,980 | 0.802× [0.776, 0.825] | 10,103 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 416.666,67 → 405.416,36 | 0.966× [0.898, 1.236] | 519.426,55 → 383.406,18 | 0.936× [0.551, 0.947] | 217.789,01 |
| Riapertura | µs | 225,583 → 228,791 | 1.066× [0.985, 1.104] | 223,708 → 223,417 | 0.999× [0.991, 1.064] | 653,042 |
| Transazione con rollback | µs | 40,666 → 40,958 | 1.041× [0.920, 1.094] | 37,542 → 37,875 | 1.009× [1.007, 1.112] | 30,084 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 79.786,81 → 85.408,77 | 0.969× [0.889, 1.225] | 82.700,67 → 85.289,30 | 1.017× [0.981, 1.082] | 31.421,84 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 68,917 → 64,500 | 0.930× [0.925, 1.043] | 69,541 → 65,375 | 0.951× [0.925, 1.060] | 19,375 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 3,166 → 1,417 | 0.448× [0.395, 2.600] | 3 → 3,291 | 1.067× [0.969, 1.167] | 4,542 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,083 → 1,084 | 0.964× [0.961, 1.125] | 1,042 → 1,125 | 1.080× [1.000, 1.217] | 4,166 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,875 → 8,750 | 1.045× [1.005, 1.181] | 8,041 → 7,750 | 0.973× [0.964, 0.975] | 6,709 |
| Equi-JOIN · prima chiamata | µs | 72,625 → 70,541 | 0.968× [0.946, 1.023] | 70,792 → 70,959 | 1.004× [0.968, 1.033] | 41,083 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,250 → 18,167 | 1.021× [0.913, 1.121] | 19,542 → 18,667 | 0.876× [0.793, 1.104] | 17 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,959 → 14,500 | 0.976× [0.899, 1.051] | 13,667 → 14,417 | 0.966× [0.956, 1.055] | 15 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,167 → 38,500 | 1.203× [0.955, 1.235] | 32,667 → 36,917 | 1.130× [0.706, 1.319] | 23,208 |
| SUM filtrata · prima chiamata | µs | 719 → 689,958 | 0.960× [0.947, 0.965] | 777,875 → 788 | 1.013× [0.986, 1.030] | 314,750 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,917 → 1,667 | 0.953× [0.780, 0.956] | 1,667 → 1,666 | 0.975× [0.909, 1.108] | 297,917 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,541 | 0.999× [0.902, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.027] | 297 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,625 → 7 | 0.798× [0.700, 1.000] | 6,917 → 7,417 | 0.976× [0.877, 1.172] | 302,834 |
| GROUP BY COUNT · prima chiamata | ms | 1,647 → 1,572 | 0.957× [0.932, 0.983] | 1,664 → 1,666 | 1.001× [0.993, 1.013] | 1,382 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.134× [0.933, 1.189] | 0,003 → 0,003 | 1.042× [1.015, 1.079] | 1,314 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.045× [0.972, 1.062] | 0,003 → 0,003 | 1.046× [1.015, 1.049] | 1,284 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.872× [0.751, 1.021] | 0,009 → 0,009 | 0.979× [0.945, 1.065] | 1,317 |
| Ricerca puntuale · prima chiamata | µs | 52,959 → 51,833 | 0.945× [0.938, 1.016] | 79,500 → 80,458 | 1.012× [0.978, 1.054] | 10,625 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,333 → 1,333 | 1.031× [0.907, 1.032] | 1,208 → 1,292 | 1.107× [0.967, 1.242] | 4,334 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,208 → 1,083 | 0.929× [0.862, 0.964] | 1,083 → 1,208 | 1.111× [1.039, 1.159] | 4,042 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,833 → 7,042 | 1.083× [0.691, 1.244] | 4,875 → 7,209 | 1.068× [1.044, 1.696] | 5,750 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 72,125 → 76,834 | 1.065× [1.027, 1.140] | 101,041 → 105,208 | 1.027× [1.020, 1.073] | 39,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 13 → 9,750 | 0.750× [0.651, 1.041] | 11,542 → 9,083 | 0.754× [0.736, 1.294] | 31,084 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,125 → 8,209 | 0.944× [0.890, 1.005] | 8,042 → 8,291 | 1.031× [0.990, 1.050] | 26,750 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15,625 → 17,583 | 1.125× [0.922, 1.522] | 17,875 → 18,292 | 1.056× [0.788, 1.063] | 35,458 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,125 → 0,984 | 0.875× [0.875, 0.875] | 2,312 → 2,172 | 0.939× [0.939, 0.939] | 0,121 |
| Picco RSS, commit | MiB | 8,781 → 8,875 | 1.012× [1.005, 1.018] | 8,781 → 8,875 | 1.009× [1.000, 1.016] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 9,797 → 9,906 | 1.011× [1.008, 1.018] | — |
| Picco RSS, caricamento sql | MiB | 7,062 → 7,141 | 1.011× [1.004, 1.016] | 7,062 → 7,141 | 1.013× [1.000, 1.018] | 6,766 |
| File principale | MiB | 1,125 → 0,984 | 0.875× [0.875, 0.875] | 2,312 → 2,172 | 0.939× [0.939, 0.939] | 0,121 |
| File principale per riga | B/riga | 117,96 → 103,22 | 0.875× [0.875, 0.875] | 242,48 → 227,74 | 0.939× [0.939, 0.939] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,438 → 6,484 | 1.007× [1.002, 1.007] | 6,438 → 6,484 | 1.007× [1.002, 1.007] | 6,516 |
| Picco RSS | MiB | 9,688 → 9,828 | 1.015× [1.010, 1.027] | 10,656 → 10,844 | 1.016× [1.016, 1.018] | 7,359 |
| Picco RSS, riapertura | MiB | 9,688 → 9,812 | 1.013× [1.008, 1.026] | 10,656 → 10,844 | 1.016× [1.016, 1.018] | 7,281 |
| Picco RSS, transazione con rollback | MiB | 9,672 → 9,797 | 1.015× [1.008, 1.024] | 10,625 → 10,828 | 1.016× [1.016, 1.019] | 7,266 |
| RSS corrente | MiB | 9,688 → 9,828 | 1.015× [1.010, 1.027] | 10,656 → 10,844 | 1.016× [1.016, 1.018] | 7,359 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,465 → 2,500 | 1.014× [1.014, 1.014] | 2,465 → 2,473 | 1.003× [1.003, 1.003] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 12,117 → 10,752 | 0.887× [0.887, 0.887] | 24,900 → 23,467 | 0.942× [0.942, 0.942] | 1,502 |
| Potenza media attribuita | W | 0,3069 → 0,3593 | 1.154× [1.141, 1.171] | 0,3350 → 0,3889 | 1.138× [1.127, 1.234] | 0,8555 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 44 → 35 | 0.783× [0.773, 0.795] | 69 → 55 | 0.797× [0.786, 0.836] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.194,50 → 1.156,70 | 0.965× [0.965, 0.978] | 1.962,80 → 1.915,40 | 0.979× [0.971, 0.986] | 1.811 |
| CPU di sistema | ms | 4,861 → 4,772 | 0.947× [0.943, 1.003] | 7,773 → 7,618 | 0.979× [0.973, 0.980] | 2,824 |
| CPU totale | ms | 11,945 → 11,567 | 0.965× [0.965, 0.978] | 19,628 → 19,154 | 0.979× [0.971, 0.986] | 18,110 |
| CPU utente | ms | 7,027 → 6,901 | 0.982× [0.940, 1.000] | 11,757 → 11,555 | 0.983× [0.966, 0.991] | 15,252 |
| Occupazione CPU del processo | % | 23,83 → 27,72 | 1.131× [1.125, 1.172] | 25,97 → 30,00 | 1.133× [1.122, 1.216] | 54,01 |
| RSS corrente a fine telemetria | MiB | 9,688 → 9,828 | 1.015× [1.010, 1.027] | 10,656 → 10,844 | 1.016× [1.016, 1.018] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,773 → 2,461 | 0.887× [0.887, 0.887] | 5,699 → 5,371 | 0.942× [0.942, 0.942] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 55,511 → 58,982 | 1.040× [1.035, 1.063] | 76,221 → 83,859 | 1.083× [1.080, 1.179] | 10,253 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,336 → 15,087 | 0.978× [0.974, 0.989] | 25,315 → 24,909 | 0.987× [0.984, 0.990] | 28,684 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.533,56 → 1.508,71 | 0.978× [0.974, 0.989] | 2.531,49 → 2.490,92 | 0.987× [0.984, 0.990] | 2.868,39 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 276 → 285 | 1.033× [1.022, 1.062] | 338 → 350 | 1.033× [1.032, 1.036] | 132 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 9,688 → 9,828 | 1.015× [1.010, 1.027] | 10,656 → 10,844 | 1.016× [1.016, 1.018] | 7,359 |
| Intervallo wall della telemetria | ms | 49,962 → 41,724 | 0.854× [0.835, 0.857] | 74,772 → 64,049 | 0.871× [0.799, 0.873] | 33,528 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 23,779 → 17,937 | 0.796× [0.719, 0.812] | 22,103 → 19,373 | 0.853× [0.822, 0.876] | 11,936 |
| Commit | ms | 23,779 → 17,937 | 0.796× [0.719, 0.812] | 22,103 → 19,373 | 0.853× [0.822, 0.876] | 5,836 |
| Caricamento con tutte le fasi previste | ms | 53,715 → 47,527 | 0.885× [0.867, 0.909] | 82,693 → 73,634 | 0.880× [0.840, 0.926] | 42,016 |
| Righe, tutte le fasi previste | righe/s | 186.169,3 → 210.405,8 | 1.130× [1.101, 1.153] | 120.929,9 → 135.806,1 | 1.137× [1.080, 1.190] | 238.003,1 |
| Consolidamento | ms | — | — | 30,025 → 25,041 | 0.786× [0.767, 0.895] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 377.415,46 → 458.001,28 | 1.229× [1.062, 1.303] | 370.370,37 → 400.032,00 | 1.063× [1.060, 1.182] | 75.233,22 |
| Caricamento durevole | ms | 53,715 → 47,527 | 0.885× [0.867, 0.909] | 51,800 → 48,558 | 0.937× [0.882, 0.943] | 42,016 |
| Righe durevoli | righe/s | 186.169,3 → 210.405,8 | 1.130× [1.101, 1.153] | 193.050,5 → 205.940,3 | 1.067× [1.060, 1.134] | 238.003,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.078,61 → 51.946,97 | 0.987× [0.959, 0.997] | 56.497,18 → 52.886,55 | 0.936× [0.866, 0.985] | 56.232,85 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 377.330,01 → 394.726,45 | 1.046× [0.854, 1.050] | 366.945,55 → 373.831,78 | 1.058× [0.777, 1.523] | 3.133,90 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 248.434,86 → 248.954,39 | 0.992× [0.990, 1.132] | 213.146,90 → 231.653,08 | 1.087× [0.862, 1.302] | 759,53 |
| Caricamento SQL | ms | 29,936 → 29,500 | 0.985× [0.947, 0.992] | 29,697 → 29,260 | 0.983× [0.920, 1.014] | 30,130 |
| Righe caricate | righe/s | 334.050,1 → 338.988,8 | 1.015× [1.008, 1.056] | 336.732,9 → 341.759,6 | 1.018× [0.986, 1.087] | 331.890,5 |
| Apertura e DDL | ms | 25,210 → 18,295 | 0.760× [0.726, 0.762] | 22,400 → 18,798 | 0.839× [0.700, 0.930] | 9,907 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 231.663,81 → 277.146,50 | 1.245× [0.773, 1.367] | 269.672,62 → 281.690,14 | 1.226× [1.016, 2.199] | 47.732,70 |
| Riapertura | µs | 242,959 → 242,667 | 0.954× [0.901, 1.085] | 237,709 → 239,542 | 0.977× [0.803, 1.154] | 714 |
| Transazione con rollback | µs | 43,875 → 45,125 | 1.028× [0.890, 1.069] | 42,625 → 41,458 | 0.973× [0.779, 1.480] | 20,333 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.567,35 → 26.052,93 | 1.016× [0.945, 1.102] | 27.605,40 → 27.039,16 | 0.979× [0.943, 1.020] | 7.389,16 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 80,583 → 82,792 | 1.034× [0.661, 1.111] | 76,458 → 76,875 | 1.024× [0.635, 1.185] | 29,875 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 2,541 → 1,292 | 0.574× [0.469, 0.940] | 2,875 → 1,333 | 0.449× [0.415, 1.000] | 12,959 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,083 → 0,958 | 0.885× [0.840, 0.961] | 0,959 → 1,041 | 1.086× [0.960, 1.174] | 12,542 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,833 → 5,250 | 1.112× [0.844, 1.156] | 4,875 → 5,042 | 1.034× [0.672, 1.123] | 14,750 |
| Equi-JOIN · prima chiamata | µs | 66,583 → 67,083 | 0.809× [0.783, 1.103] | 69,041 → 66,083 | 0.957× [0.870, 1.231] | 39,041 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,667 → 15,334 | 0.998× [0.898, 1.034] | 14,583 → 17 | 1.166× [1.017, 1.198] | 16,667 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,500 → 13,125 | 0.963× [0.946, 1.009] | 13,667 → 13,416 | 0.982× [0.963, 1.035] | 15 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 28,583 → 34,459 | 1.161× [1.117, 1.302] | 26,250 → 31,042 | 1.109× [1.094, 1.229] | 21,583 |
| SUM filtrata · prima chiamata | µs | 814,458 → 787,250 | 0.967× [0.881, 0.974] | 745,959 → 749,208 | 1.004× [0.920, 1.048] | 333,833 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,667 → 1,666 | 1.054× [0.999, 1.117] | 1,625 → 1,667 | 0.949× [0.870, 1.081] | 318,333 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,500 | 1.000× [0.972, 1.091] | 1,459 → 1,458 | 0.971× [0.875, 1.091] | 316,875 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,667 → 6,084 | 0.913× [0.867, 1.000] | 7,083 → 6,750 | 0.918× [0.871, 1.500] | 321,667 |
| GROUP BY COUNT · prima chiamata | ms | 1,730 → 1,641 | 0.940× [0.937, 0.991] | 1,652 → 1,649 | 1.004× [0.999, 1.026] | 1,362 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.000× [0.915, 1.077] | 0,003 → 0,003 | 0.944× [0.590, 1.047] | 1,318 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.032× [0.884, 1.066] | 0,003 → 0,003 | 0.957× [0.954, 1.033] | 1,312 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.933× [0.756, 1.158] | 0,011 → 0,010 | 0.891× [0.824, 1.308] | 1,321 |
| Ricerca puntuale · prima chiamata | µs | 55,667 → 51,583 | 0.927× [0.736, 0.964] | 114 → 112,042 | 0.983× [0.856, 1.159] | 35,708 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 4,167 → 2,625 | 0.630× [0.447, 1.245] | 2,750 → 2,625 | 0.803× [0.430, 1.105] | 20,833 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,208 → 2,125 | 0.943× [0.895, 1.041] | 2,250 → 2,208 | 0.942× [0.736, 0.981] | 19,208 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,125 → 6,542 | 1.068× [0.763, 1.425] | 7,208 → 6,167 | 0.850× [0.310, 1.088] | 24,250 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 169,958 → 180,583 | 1.077× [0.861, 1.109] | 269,667 → 279,958 | 0.902× [0.789, 1.205] | 161,708 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,792 → 33,166 | 0.953× [0.933, 1.003] | 32,583 → 33,041 | 1.014× [0.999, 1.022] | 134,958 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,458 → 31,250 | 0.993× [0.973, 1.037] | 31,500 → 31,792 | 1.004× [0.997, 1.017] | 131,334 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 51 → 57,792 | 1.028× [0.813, 1.133] | 50,666 → 54,709 | 1.080× [0.941, 1.148] | 141,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,594 → 1,453 | 0.912× [0.912, 0.912] | 3,031 → 2,891 | 0.954× [0.954, 0.954] | 0,895 |
| Picco RSS, commit | MiB | 11,109 → 10,969 | 0.985× [0.985, 1.001] | 11,094 → 10,969 | 0.990× [0.989, 0.994] | 8 |
| Picco RSS, consolidamento | MiB | — | — | 12,906 → 12,750 | 0.988× [0.987, 0.998] | — |
| Picco RSS, caricamento sql | MiB | 7,656 → 7,625 | 0.994× [0.990, 1.017] | 7,641 → 7,641 | 1.002× [0.998, 1.002] | 8 |
| File principale | MiB | 1,594 → 1,453 | 0.912× [0.912, 0.912] | 3,031 → 2,891 | 0.954× [0.954, 0.954] | 0,895 |
| File principale per riga | B/riga | 167,12 → 152,37 | 0.912× [0.912, 0.912] | 317,85 → 303,10 | 0.954× [0.954, 0.954] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,484 | 1.002× [1.002, 1.010] | 6,469 → 6,500 | 1.002× [1.002, 1.005] | 6,547 |
| Picco RSS | MiB | 12,250 → 12,188 | 0.995× [0.992, 1.012] | 14,125 → 14,141 | 1.001× [0.996, 1.003] | 8,688 |
| Picco RSS, riapertura | MiB | 12,250 → 12,188 | 0.994× [0.992, 1.013] | 14,094 → 14,141 | 1.003× [0.996, 1.003] | 8,609 |
| Picco RSS, transazione con rollback | MiB | 12,219 → 12,156 | 0.992× [0.992, 1.013] | 14,078 → 14,109 | 1.002× [0.996, 1.003] | 8,609 |
| RSS corrente | MiB | 12,250 → 12,188 | 0.995× [0.992, 1.012] | 14,125 → 14,141 | 1.001× [0.996, 1.003] | 8,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,784 → 3,935 | 1.040× [1.040, 1.040] | 3,885 → 3,961 | 1.019× [1.019, 1.019] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,635 → 2,499 | 0.948× [0.948, 0.948] | 5,146 → 5,002 | 0.972× [0.972, 0.972] | 0,828 |
| Potenza media attribuita | W | 0,6792 → 0,7921 | 1.161× [1.159, 1.178] | 0,6673 → 0,7490 | 1.104× [1.093, 1.217] | 1,0508 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 47 → 38 | 0.804× [0.776, 0.851] | 71 → 62 | 0.859× [0.840, 0.873] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.148,40 → 4.049,50 | 0.963× [0.960, 0.986] | 5.443,60 → 5.340,30 | 0.981× [0.928, 1.024] | 4.793,70 |
| CPU di sistema | ms | 7,825 → 7,642 | 0.978× [0.883, 0.995] | 12,974 → 12,913 | 0.997× [0.876, 1.121] | 6,175 |
| CPU totale | ms | 41,484 → 40,495 | 0.963× [0.960, 0.986] | 54,436 → 53,403 | 0.981× [0.928, 1.024] | 47,937 |
| CPU utente | ms | 33,474 → 32,888 | 0.982× [0.956, 0.983] | 41,462 → 40,669 | 0.976× [0.945, 0.997] | 41,746 |
| Occupazione CPU del processo | % | 49,54 → 57,03 | 1.150× [1.123, 1.151] | 49,84 → 55,39 | 1.122× [1.098, 1.143] | 74,39 |
| RSS corrente a fine telemetria | MiB | 12,250 → 12,188 | 0.995× [0.992, 1.012] | 14,125 → 14,141 | 1.001× [0.996, 1.003] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 6,031 → 5,719 | 0.948× [0.948, 0.948] | 11,777 → 11,449 | 0.972× [0.972, 0.972] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 72,720 → 80,897 | 1.109× [1.107, 1.132] | 107,824 → 118,353 | 1.088× [1.066, 1.197] | 29,402 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 56,753 → 56,001 | 0.991× [0.987, 0.994] | 72,887 → 72,457 | 0.988× [0.986, 0.997] | 67,947 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.675,27 → 5.600,06 | 0.991× [0.987, 0.994] | 7.288,67 → 7.245,71 | 0.988× [0.986, 0.997] | 6.794,68 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 440 → 436 | 0.991× [0.986, 1.021] | 560 → 561 | 1.002× [0.993, 1.005] | 217 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,250 → 12,188 | 0.995× [0.992, 1.012] | 14,125 → 14,141 | 1.001× [0.996, 1.003] | 8,688 |
| Intervallo wall della telemetria | ms | 82,938 → 70,691 | 0.855× [0.837, 0.856] | 109,227 → 96,738 | 0.893× [0.812, 0.912] | 64,436 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 80,683 → 71,246 | 0.885× [0.794, 0.898] | 80,285 → 73,484 | 0.918× [0.899, 0.932] | 34,265 |
| Commit | ms | 80,683 → 71,246 | 0.885× [0.794, 0.898] | 80,285 → 73,484 | 0.918× [0.899, 0.932] | 9,179 |
| Caricamento con tutte le fasi previste | ms | 367,519 → 354,391 | 0.973× [0.937, 0.975] | 523,422 → 513,646 | 0.983× [0.981, 0.983] | 354,189 |
| Righe, tutte le fasi previste | righe/s | 272.094,9 → 282.173,9 | 1.027× [1.025, 1.067] | 191.050,3 → 194.686,7 | 1.017× [1.017, 1.019] | 282.334,8 |
| Consolidamento | ms | — | — | 155,893 → 153,062 | 0.986× [0.966, 1.046] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 331.455,09 → 397.361,52 | 1.199× [0.926, 1.565] | 355.012,78 → 358.191,85 | 1.009× [0.994, 1.035] | 520,89 |
| Caricamento durevole | ms | 367,519 → 354,391 | 0.973× [0.937, 0.975] | 368,632 → 362,074 | 0.982× [0.959, 0.988] | 354,189 |
| Righe durevoli | righe/s | 272.094,9 → 282.173,9 | 1.027× [1.025, 1.067] | 271.273,5 → 276.186,4 | 1.018× [1.012, 1.043] | 282.334,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 53.523,45 → 48.622,52 | 0.909× [0.856, 1.043] | 52.402,11 → 49.896,22 | 0.979× [0.799, 1.019] | 53.619,30 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 201.336,88 → 272.732,23 | 1.278× [1.195, 1.367] | 283.029,55 → 202.699,96 | 0.721× [0.637, 0.801] | 191,47 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 228.133,41 → 224.719,10 | 1.080× [0.978, 1.119] | 249.987,50 → 241.464,24 | 0.944× [0.857, 1.004] | 51,21 |
| Caricamento SQL | ms | 286,014 → 283,146 | 0.997× [0.977, 0.999] | 287,245 → 284,966 | 0.997× [0.970, 1.013] | 319,876 |
| Righe caricate | righe/s | 349.633,5 → 353.174,9 | 1.003× [1.001, 1.023] | 348.135,1 → 350.919,3 | 1.003× [0.987, 1.031] | 312.621,1 |
| Apertura e DDL | ms | 24,357 → 22,006 | 0.873× [0.796, 0.906] | 23,652 → 22,339 | 0.930× [0.844, 0.944] | 10,342 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 283.671,85 → 329.663,08 | 1.162× [0.920, 1.374] | 260.308,20 → 329.706,56 | 1.274× [1.132, 1.299] | 46.692,32 |
| Riapertura | µs | 283,125 → 262,875 | 0.928× [0.863, 1.050] | 266,750 → 287,167 | 1.095× [1.077, 1.224] | 798,458 |
| Transazione con rollback | µs | 57,708 → 55,958 | 0.970× [0.860, 1.109] | 52,209 → 57,917 | 1.171× [1.027, 1.375] | 24,666 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.422,20 → 26.996,53 | 0.982× [0.962, 1.071] | 27.893,85 → 26.425,94 | 0.947× [0.808, 1.042] | 7.336,32 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,110 → 0,117 | 1.063× [0.695, 1.097] | 0,104 → 0,114 | 1.086× [1.040, 1.616] | 2,453 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,003 → 0,001 | 0.438× [0.427, 1.094] | 0,001 → 0,001 | 0.912× [0.436, 0.943] | 1,914 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000916 | 0.800× [0.687, 1.083] | 0,001 → 0,001 | 1.000× [0.917, 1.041] | 1,902 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,006 | 0.985× [0.976, 1.088] | 0,005 → 0,006 | 1.000× [0.971, 1.125] | 1,952 |
| Equi-JOIN · prima chiamata | µs | 69,750 → 70,958 | 0.991× [0.887, 1.078] | 69,417 → 72,625 | 1.064× [1.046, 1.272] | 40,459 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17 → 17,583 | 1.071× [0.878, 1.201] | 18,458 → 16,750 | 0.928× [0.894, 0.937] | 17,709 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,333 → 13,500 | 0.942× [0.918, 0.970] | 14,042 → 13,583 | 0.967× [0.922, 0.982] | 15,292 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 25,708 → 35,959 | 1.359× [1.103, 1.402] | 27,375 → 34,542 | 1.213× [1.203, 2.002] | 23,458 |
| SUM filtrata · prima chiamata | ms | 8,708 → 8,264 | 0.942× [0.892, 0.952] | 7,597 → 7,667 | 1.034× [0.998, 1.092] | 5,265 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.926× [0.667, 0.953] | 0,002 → 0,002 | 1.076× [1.049, 1.105] | 5,223 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.944× [0.826, 1.001] | 0,002 → 0,002 | 1.000× [0.999, 1.027] | 5,214 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,017 → 0,012 | 0.775× [0.680, 0.933] | 0,011 → 0,017 | 1.504× [1.290, 1.906] | 5,232 |
| GROUP BY COUNT · prima chiamata | ms | 8,694 → 8,471 | 0.974× [0.889, 0.997] | 7,672 → 7,638 | 0.988× [0.987, 1.057] | 19,863 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.045× [0.901, 1.104] | 0,003 → 0,003 | 0.985× [0.957, 1.030] | 19,445 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.938, 1.032] | 0,003 → 0,003 | 1.000× [0.984, 1.000] | 19,385 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,009 | 0.914× [0.581, 1.037] | 0,009 → 0,010 | 1.129× [0.995, 1.356] | 19,783 |
| Ricerca puntuale · prima chiamata | µs | 59,875 → 61,167 | 1.059× [0.810, 1.087] | 129,875 → 120,167 | 0.932× [0.925, 1.008] | 47,250 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,583 → 2,208 | 0.963× [0.855, 0.970] | 2,625 → 2,125 | 0.784× [0.762, 0.869] | 19,625 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,042 | 1.043× [0.960, 1.060] | 2,125 → 1,958 | 0.921× [0.904, 0.941] | 18,334 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6 → 6,291 | 1.050× [0.561, 1.222] | 6,541 → 6,250 | 0.987× [0.829, 1.057] | 26,041 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 160,750 → 181,542 | 1.129× [0.829, 1.182] | 265 → 274,041 | 1.106× [0.952, 1.159] | 169,209 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,833 → 33,292 | 1.006× [0.989, 1.018] | 32,041 → 33,458 | 1.008× [0.928, 1.048] | 135,917 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,666 → 32,041 | 1.013× [0.997, 1.032] | 31,375 → 31,709 | 1.011× [1.009, 1.012] | 131 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 49,583 → 49,375 | 0.983× [0.771, 1.121] | 48,667 → 56,667 | 1.164× [0.832, 1.872] | 143 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,281 → 12,938 | 0.906× [0.906, 0.906] | 27,375 → 26,031 | 0.951× [0.951, 0.951] | 8,969 |
| Picco RSS, commit | MiB | 13,359 → 13,375 | 1.001× [0.999, 1.005] | 13,344 → 13,391 | 1.002× [1.001, 1.004] | 9,297 |
| Picco RSS, consolidamento | MiB | — | — | 14,109 → 14,234 | 1.008× [1.007, 1.009] | — |
| Picco RSS, caricamento sql | MiB | 7,594 → 7,625 | 1.004× [1.002, 1.004] | 7,547 → 7,625 | 1.008× [1.004, 1.010] | 9,297 |
| File principale | MiB | 14,281 → 12,938 | 0.906× [0.906, 0.906] | 27,375 → 26,031 | 0.951× [0.951, 0.951] | 8,969 |
| File principale per riga | B/riga | 149,75 → 135,66 | 0.906× [0.906, 0.906] | 287,05 → 272,96 | 0.951× [0.951, 0.951] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,453 → 6,484 | 1.005× [1.000, 1.010] | 6,484 → 6,484 | 1.000× [1.000, 1.002] | 6,531 |
| Picco RSS | MiB | 14,500 → 14,547 | 1.003× [0.996, 1.016] | 15,391 → 15,516 | 1.008× [1.007, 1.014] | 11,562 |
| Picco RSS, riapertura | MiB | 14,500 → 14,531 | 1.002× [0.996, 1.016] | 15,375 → 15,516 | 1.008× [1.007, 1.015] | 11,562 |
| Picco RSS, transazione con rollback | MiB | 14,484 → 14,516 | 1.002× [0.997, 1.015] | 15,375 → 15,516 | 1.008× [1.007, 1.015] | 11,562 |
| RSS corrente | MiB | 14,500 → 14,547 | 1.003× [0.996, 1.016] | 15,391 → 15,516 | 1.008× [1.007, 1.014] | 11,547 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,973 → 5,125 | 1.030× [1.030, 1.030] | 5,066 → 5,146 | 1.016× [0.986, 1.016] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,103 → 2,897 | 0.934× [0.934, 0.934] | 6,059 → 5,852 | 0.966× [0.938, 0.966] | 0,885 |
| Potenza media attribuita | W | 1,2516 → 1,2974 | 1.023× [1.014, 1.066] | 1,1871 → 1,2008 | 1.015× [1.004, 1.015] | 1,2838 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 65 → 55 | 0.833× [0.831, 0.968] | 156 → 139 | 0.891× [0.877, 0.969] | 35 |
| CPU totale per riga logica del carico | ns/riga | 3.692,80 → 3.616,88 | 0.988× [0.942, 0.989] | 5.006,56 → 4.948,56 | 0.991× [0.987, 0.993] | 5.085,39 |
| CPU di sistema | ms | 57,622 → 55,901 | 0.986× [0.742, 1.027] | 110,108 → 109,644 | 0.982× [0.980, 1.065] | 80,292 |
| CPU totale | ms | 369,280 → 361,688 | 0.988× [0.942, 0.989] | 500,656 → 494,856 | 0.991× [0.987, 0.993] | 508,539 |
| CPU utente | ms | 311,658 → 305,796 | 0.981× [0.981, 0.989] | 390,548 → 386,438 | 0.989× [0.971, 0.996] | 429,714 |
| Occupazione CPU del processo | % | 89,41 → 91,16 | 1.019× [1.018, 1.020] | 88,40 → 89,16 | 1.011× [1.007, 1.012] | 95,91 |
| RSS corrente a fine telemetria | MiB | 14,500 → 14,547 | 1.003× [0.996, 1.016] | 15,391 → 15,516 | 1.008× [1.007, 1.014] | 11,531 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 71,023 → 66,301 | 0.934× [0.934, 0.934] | 138,684 → 133,945 | 0.966× [0.938, 0.966] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 171,968 → 168,972 | 0.963× [0.962, 1.008] | 244,881 → 240,130 | 0.983× [0.957, 0.986] | 38,184 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 516,928 → 509,059 | 0.987× [0.983, 0.993] | 672,291 → 668,797 | 0.995× [0.983, 0.997] | 681,539 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.169,28 → 5.090,59 | 0.987× [0.983, 0.993] | 6.722,91 → 6.687,97 | 0.995× [0.983, 0.997] | 6.815,39 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 585 → 587 | 1.003× [0.993, 1.026] | 641 → 649 | 1.012× [1.011, 1.022] | 400 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,500 → 14,547 | 1.003× [0.996, 1.016] | 15,391 → 15,516 | 1.008× [1.007, 1.014] | 11,562 |
| Intervallo wall della telemetria | ms | 413,004 → 392,376 | 0.969× [0.926, 0.970] | 566,331 → 555,129 | 0.980× [0.979, 0.982] | 530,219 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 608,797 → 576,305 | 0.921× [0.903, 0.985] | 618,505 → 583,470 | 0.934× [0.907, 1.023] | 115,333 |
| Commit | ms | 608,797 → 576,305 | 0.921× [0.903, 0.985] | 618,505 → 583,470 | 0.934× [0.907, 1.023] | 8,918 |
| Caricamento con tutte le fasi previste | s | 3,459 → 3,392 | 0.984× [0.973, 0.995] | 4,863 → 4,794 | 0.978× [0.974, 0.990] | 3,335 |
| Righe, tutte le fasi previste | righe/s | 289.102,0 → 294.781,3 | 1.016× [1.005, 1.027] | 205.627,1 → 208.590,8 | 1.022× [1.010, 1.027] | 299.842,8 |
| Consolidamento | s | — | — | 1,420 → 1,378 | 0.965× [0.939, 1.019] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 343.902,61 → 428.559,18 | 1.246× [0.991, 1.496] | 369.221,68 → 306.128,70 | 0.871× [0.768, 0.923] | 42,34 |
| Caricamento durevole | s | 3,459 → 3,392 | 0.984× [0.973, 0.995] | 3,439 → 3,380 | 0.979× [0.978, 0.995] | 3,335 |
| Righe durevoli | righe/s | 289.102,0 → 294.781,3 | 1.016× [1.005, 1.027] | 290.761,6 → 295.854,9 | 1.022× [1.005, 1.023] | 299.842,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.230,05 → 48.231,82 | 0.946× [0.911, 1.075] | 56.871,82 → 50.313,45 | 0.909× [0.822, 0.926] | 55.969,73 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 139.051,12 → 141.015,88 | 1.009× [0.895, 1.118] | 116.052,36 → 134.379,70 | 1.158× [0.753, 1.412] | 16,67 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 128.063,93 → 98.681,61 | 0.780× [0.766, 1.025] | 88.627,34 → 120.606,89 | 1.273× [1.086, 1.415] | 4,73 |
| Caricamento SQL | s | 2,839 → 2,808 | 0.989× [0.984, 1.011] | 2,821 → 2,788 | 0.990× [0.989, 0.993] | 3,218 |
| Righe caricate | righe/s | 352.226,1 → 356.133,0 | 1.011× [0.989, 1.016] | 354.517,0 → 358.620,2 | 1.011× [1.007, 1.012] | 310.770,8 |
| Apertura e DDL | ms | 27,733 → 23,449 | 0.912× [0.780, 0.928] | 28,543 → 23,885 | 0.812× [0.718, 1.224] | 11,283 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 172.407,85 → 227.272,73 | 1.280× [0.868, 1.318] | 228.133,41 → 208.689,85 | 1.026× [0.770, 1.437] | 46.135,68 |
| Riapertura | ms | 0,377 → 0,381 | 1.001× [0.988, 1.051] | 0,391 → 0,377 | 0.962× [0.699, 1.051] | 1,036 |
| Transazione con rollback | µs | 64 → 67,542 | 1.055× [0.921, 1.086] | 63,209 → 67,667 | 1.071× [0.902, 1.113] | 23,292 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.548,86 → 28.449,50 | 1.072× [1.045, 1.130] | 27.278,88 → 27.118,79 | 0.994× [0.982, 0.995] | 7.123,36 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,114 → 0,121 | 1.003× [0.836, 1.093] | 0,114 → 0,116 | 1.009× [0.971, 1.076] | 24,448 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.001× [0.380, 1.130] | 0,001 → 0,001 | 0.895× [0.818, 1.097] | 23,615 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,001 | 0.923× [0.815, 1.092] | 0,000959 → 0,000959 | 1.001× [0.912, 1.125] | 23,541 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.953× [0.846, 1.066] | 0,007 → 0,008 | 1.151× [0.843, 1.766] | 23,692 |
| Equi-JOIN · prima chiamata | µs | 75,625 → 76,583 | 0.976× [0.864, 1.096] | 74,625 → 74,250 | 0.995× [0.972, 1.108] | 38,041 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,625 → 19,250 | 1.022× [0.921, 1.092] | 14,833 → 17,083 | 1.071× [1.038, 1.183] | 16,875 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,125 → 14,625 | 1.018× [0.997, 1.038] | 13,542 → 13,792 | 1.009× [0.975, 1.041] | 15,625 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 29,292 → 30,542 | 1.106× [1.016, 1.293] | 27,584 → 35,125 | 1.273× [1.126, 1.641] | 21,625 |
| SUM filtrata · prima chiamata | ms | 88,929 → 84,822 | 0.960× [0.949, 1.004] | 71,337 → 76,538 | 1.073× [0.981, 1.085] | 59,669 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.100× [0.878, 1.129] | 0,002 → 0,002 | 1.023× [0.937, 1.146] | 59,990 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 → 0,001 | 1.000× [0.971, 1.200] | 0,002 → 0,002 | 1.055× [1.027, 1.083] | 59,815 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,029 → 0,029 | 1.016× [0.843, 1.099] | 0,035 → 0,030 | 0.841× [0.670, 1.351] | 61,257 |
| GROUP BY COUNT · prima chiamata | ms | 94,951 → 91,538 | 0.964× [0.953, 1.014] | 76,839 → 80,832 | 1.052× [1.021, 1.053] | 212,747 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.223× [1.165, 1.243] | 0,003 → 0,003 | 0.987× [0.958, 1.023] | 211,568 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.048× [0.941, 1.098] | 0,003 → 0,003 | 1.097× [0.985, 1.194] | 210,507 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,028 → 0,031 | 1.006× [0.654, 1.308] | 0,036 → 0,026 | 0.728× [0.598, 1.127] | 212,557 |
| Ricerca puntuale · prima chiamata | µs | 91,958 → 94 | 1.002× [0.990, 1.022] | 160,375 → 164,208 | 1.031× [0.864, 1.135] | 84,291 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 → 2,750 | 1.100× [0.551, 1.140] | 2,625 → 2,292 | 0.873× [0.831, 1.250] | 20 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,208 | 1.080× [0.962, 1.081] | 2 → 2,041 | 1.020× [0.870, 1.130] | 18,416 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 14,917 → 8,083 | 0.673× [0.427, 0.777] | 8,375 → 8,542 | 1.265× [0.721, 1.351] | 25,125 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 184,958 → 200,458 | 1.092× [1.084, 1.129] | 345,583 → 368,708 | 1.009× [0.941, 1.088] | 175,667 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,250 → 33,083 | 0.979× [0.932, 1.017] | 33 → 33,125 | 1.025× [0.938, 1.031] | 139,875 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,500 → 31,750 | 1.007× [0.981, 1.030] | 31,750 → 32,125 | 1.005× [1.004, 1.031] | 134,708 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 51,417 → 41 | 0.792× [0.756, 0.875] | 50,084 → 51,458 | 1.020× [0.857, 1.077] | 147,333 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 288,109 → 272,109 | 0.944× [0.944, 0.944] | 96,062 |
| Picco RSS, commit | MiB | 13,391 → 13,500 | 1.008× [1.007, 1.009] | 13,391 → 13,469 | 1.006× [0.999, 1.008] | 9,594 |
| Picco RSS, consolidamento | MiB | — | — | 13,719 → 13,875 | 1.011× [1.003, 1.017] | — |
| Picco RSS, caricamento sql | MiB | 7,562 → 7,672 | 1.014× [1.014, 1.014] | 7,562 → 7,625 | 1.006× [0.992, 1.008] | 9,594 |
| File principale | MiB | 143,344 → 129,797 | 0.905× [0.905, 0.905] | 273,281 → 259,734 | 0.950× [0.950, 0.950] | 89,723 |
| File principale per riga | B/riga | 150,31 → 136,10 | 0.905× [0.905, 0.905] | 286,56 → 272,35 | 0.950× [0.950, 0.950] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,516 | 1.007× [1.002, 1.010] | 6,469 → 6,484 | 1.002× [1.002, 1.005] | 6,531 |
| Picco RSS | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.015] | 11,844 |
| Picco RSS, riapertura | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.014] | 11,844 |
| Picco RSS, transazione con rollback | MiB | 14,578 → 14,672 | 1.008× [1.006, 1.010] | 15,078 → 15,234 | 1.010× [1.007, 1.014] | 11,844 |
| RSS corrente | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.015] | 11,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,983 → 5,187 | 1.041× [1.026, 1.041] | 5,078 → 5,185 | 1.021× [1.011, 1.021] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,121 → 2,941 | 0.942× [0.929, 0.942] | 6,063 → 5,883 | 0.970× [0.961, 0.970] | 0,881 |
| Potenza media attribuita | W | 1,3656 → 1,3769 | 1.005× [1.004, 1.019] | 1,2943 → 1,3005 | 1.010× [1.000, 1.013] | 1,3056 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 125 → 106 | 0.841× [0.768, 1.140] | 747 → 650 | 0.870× [0.693, 0.982] | 76 |
| CPU totale per riga logica del carico | ns/riga | 3.637,93 → 3.557,74 | 0.984× [0.975, 0.992] | 4.926,57 → 4.887,94 | 0.986× [0.979, 0.992] | 5.115,29 |
| CPU di sistema | s | 0,544 → 0,517 | 0.984× [0.910, 1.006] | 1,062 → 1,052 | 0.990× [0.950, 1.036] | 0,752 |
| CPU totale | s | 3,638 → 3,558 | 0.984× [0.975, 0.992] | 4,927 → 4,888 | 0.986× [0.979, 0.992] | 5,115 |
| CPU utente | s | 3,083 → 3,041 | 0.987× [0.980, 0.993] | 3,884 → 3,808 | 0.985× [0.980, 0.988] | 4,367 |
| Occupazione CPU del processo | % | 98,30 → 98,40 | 1.001× [0.997, 1.003] | 97,56 → 97,86 | 1.004× [0.998, 1.009] | 99,42 |
| RSS corrente a fine telemetria | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.015] | 11,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 4 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 818,248 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,698 → 0,657 | 0.942× [0.929, 0.942] | 1,355 → 1,315 | 0.970× [0.961, 0.970] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 193,078 → 185,082 | 0.959× [0.934, 0.970] | 273,955 → 266,371 | 0.993× [0.967, 0.994] | 39,204 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,033 → 4,983 | 0.990× [0.987, 1.000] | 6,556 → 6,504 | 0.989× [0.987, 0.994] | 6,725 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.032,58 → 4.983,47 | 0.990× [0.987, 1.000] | 6.556,43 → 6.504,11 | 0.989× [0.987, 0.994] | 6.725,25 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 589 → 597 | 1.012× [1.012, 1.017] | 622 → 632 | 1.016× [1.013, 1.023] | 422 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,578 → 14,703 | 1.008× [1.007, 1.011] | 15,078 → 15,250 | 1.011× [1.008, 1.015] | 11,844 |
| Intervallo wall della telemetria | s | 3,700 → 3,619 | 0.983× [0.972, 0.995] | 5,066 → 5,006 | 0.978× [0.976, 0.994] | 5,145 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 58,67 → 80,94 | 1.379× [1.302, 1.533] | 58,42 → 80,66 | 1.381× [1.285, 1.414] | 85,83 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 505,66 → 501,34 | 0.992× [0.965, 1.153] | 442,77 → 518,66 | 1.171× [1.124, 1.245] | 48.908,68 |
| DELETE batch · frequenza di servizio | op/s | 52,57 → 69,69 | 1.326× [1.256, 1.485] | 51,55 → 70,14 | 1.363× [1.271, 1.373] | 85,66 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 58,62 → 82,59 | 1.401× [1.396, 1.563] | 58,56 → 80,80 | 1.380× [1.293, 1.444] | 88,83 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 601,39 → 688,15 | 1.128× [1.029, 1.385] | 585,87 → 660,05 | 1.127× [1.065, 1.276] | 16.348,45 |
| INSERT batch · frequenza di servizio | op/s | 53,42 → 73,74 | 1.371× [1.357, 1.545] | 53,32 → 71,68 | 1.344× [1.276, 1.427] | 88,33 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 59,24 → 84,63 | 1.428× [1.374, 1.569] | 59,24 → 82,51 | 1.393× [1.314, 1.424] | 83,75 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 479,32 → 506,18 | 1.068× [1.031, 1.165] | 489,48 → 505,31 | 1.078× [0.999, 1.095] | 26.725,13 |
| UPDATE batch · frequenza di servizio | op/s | 52,73 → 72,26 | 1.370× [1.332, 1.517] | 52,98 → 70,84 | 1.337× [1.282, 1.380] | 83,48 |
| Consolidamento | ms | 0 → 0 | — | 16,884 → 12,922 | 0.765× [0.680, 0.767] | 0 |
| Commit in preparazione | ms | 15,184 → 12,310 | 0.741× [0.401, 0.811] | 16,249 → 11,280 | 0.673× [0.654, 0.757] | 8,568 |
| Caricamento in preparazione | ms | 1,230 → 0,973 | 0.791× [0.401, 0.949] | 0,819 → 0,844 | 1.025× [0.742, 2.124] | 0,531 |
| Preparazione | ms | 44,581 → 34,485 | 0.783× [0.413, 0.867] | 60,154 → 46,312 | 0.766× [0.756, 0.846] | 19,028 |
| Apertura e schema in preparazione | ms | 28,494 → 21,743 | 0.763× [0.421, 0.950] | 25,398 → 21,246 | 0.833× [0.801, 0.965] | 9,929 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 60,92 → 88,69 | 1.412× [1.410, 1.543] | 64,49 → 88,75 | 1.382× [1.334, 1.401] | 87,65 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 553,49 → 534,11 | 0.943× [0.904, 1.162] | 561,28 → 588,43 | 1.048× [0.964, 1.102] | 81.163,17 |
| DELETE singolo · frequenza di servizio | op/s | 54,85 → 76,06 | 1.344× [1.339, 1.496] | 57,74 → 76,36 | 1.340× [1.298, 1.346] | 87,54 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 60,57 → 89,97 | 1.485× [1.356, 1.525] | 63,71 → 88,69 | 1.392× [1.301, 1.417] | 86,01 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 664,12 → 596,74 | 0.899× [0.809, 1.054] | 651,42 → 630,71 | 0.968× [0.871, 1.133] | 65.997,41 |
| INSERT singolo · frequenza di servizio | op/s | 55,51 → 78,18 | 1.408× [1.286, 1.469] | 57,45 → 77,03 | 1.345× [1.261, 1.361] | 85,88 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,25 → 92,25 | 1.535× [1.379, 1.568] | 64,22 → 88,61 | 1.406× [1.315, 1.406] | 86,52 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 622,74 → 602,43 | 0.967× [0.867, 1.118] | 599,29 → 600,37 | 1.002× [0.925, 1.116] | 51.162,99 |
| UPDATE singolo · frequenza di servizio | op/s | 55,76 → 81,02 | 1.458× [1.312, 1.513] | 57,99 → 77,09 | 1.343× [1.276, 1.370] | 86,36 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 18,833 → 14,040 | 0.746× [0.703, 0.796] | 19,427 → 13,861 | 0.714× [0.712, 0.787] | 11,775 |
| DELETE batch · P95 | ms | 21,520 → 16,559 | 0.769× [0.623, 0.827] | 21,514 → 17,534 | 0.808× [0.762, 0.820] | 14,986 |
| DELETE batch · P99 | ms | 22,492 → 19,680 | 0.875× [0.528, 0.969] | 22,424 → 21,090 | 0.883× [0.803, 1.001] | 18,134 |
| DELETE batch · minimo dei campioni | ms | 15,886 → 9,822 | 0.618× [0.543, 0.725] | 16,459 → 10,856 | 0.654× [0.648, 0.786] | 9,862 |
| DELETE batch · massimo dei campioni | ms | 27,409 → 20,778 | 0.779× [0.540, 0.797] | 26,600 → 22,458 | 0.859× [0.787, 0.916] | 23,532 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 16,992 → 12,277 | 0.722× [0.685, 0.770] | 17,246 → 12,282 | 0.712× [0.696, 0.766] | 11,747 |
| DELETE batch, commit e checkpoint · P95 | ms | 18,491 → 13,962 | 0.755× [0.557, 0.798] | 18,432 → 14,498 | 0.764× [0.744, 0.829] | 14,968 |
| DELETE batch, commit e checkpoint · P99 | ms | 19,445 → 18,603 | 0.957× [0.492, 1.020] | 19,111 → 19,451 | 0.924× [0.866, 1.069] | 18,109 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 14,430 → 8,197 | 0.568× [0.531, 0.652] | 13,745 → 9,208 | 0.659× [0.632, 0.690] | 9,833 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 24,750 → 19,083 | 0.775× [0.513, 0.783] | 23,907 → 20,327 | 0.888× [0.783, 0.964] | 23,498 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,667 → 1,831 | 1.083× [0.977, 1.116] | 2,146 → 1,658 | 0.842× [0.671, 0.851] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 3,112 → 3,049 | 0.980× [0.907, 1.015] | 3,183 → 3,033 | 0.951× [0.947, 0.971] | 0,029 |
| DELETE batch, esecuzione · P99 | ms | 3,164 → 3,158 | 0.998× [0.967, 1.034] | 3,249 → 3,170 | 0.989× [0.976, 1.009] | 0,031 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,088 → 1,063 | 0.977× [0.923, 1.010] | 1,120 → 1,130 | 0.988× [0.968, 1.016] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,203 → 3,279 | 1.023× [0.968, 1.099] | 3,277 → 3,237 | 0.978× [0.965, 1.003] | 0,031 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 18,936 → 13,055 | 0.689× [0.658, 0.754] | 18,933 → 13,871 | 0.733× [0.694, 0.774] | 10,985 |
| INSERT batch · P95 | ms | 20,733 → 15,663 | 0.767× [0.576, 0.785] | 20,834 → 15,877 | 0.762× [0.707, 0.914] | 13,933 |
| INSERT batch · P99 | ms | 21,824 → 16,535 | 0.763× [0.440, 0.955] | 21,862 → 19,843 | 0.908× [0.654, 0.950] | 19,080 |
| INSERT batch · minimo dei campioni | ms | 15,899 → 9,890 | 0.622× [0.558, 0.624] | 15,860 → 11,791 | 0.745× [0.623, 0.792] | 9,866 |
| INSERT batch · massimo dei campioni | ms | 26,680 → 19,060 | 0.629× [0.477, 0.846] | 24,659 → 20,849 | 0.835× [0.672, 1.043] | 19,889 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 17,186 → 11,946 | 0.695× [0.661, 0.733] | 17,045 → 12,360 | 0.725× [0.699, 0.754] | 10,920 |
| INSERT batch, commit e checkpoint · P95 | ms | 18,430 → 13,887 | 0.754× [0.536, 0.776] | 18,537 → 14,193 | 0.766× [0.722, 0.902] | 13,857 |
| INSERT batch, commit e checkpoint · P99 | ms | 19,361 → 14,312 | 0.744× [0.401, 1.004] | 19,394 → 17,551 | 0.905× [0.639, 0.973] | 19,019 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 14,744 → 8,469 | 0.574× [0.521, 0.589] | 14,503 → 10,345 | 0.717× [0.599, 0.764] | 9,799 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 24,684 → 18,260 | 0.595× [0.477, 0.815] | 23,508 → 19,879 | 0.823× [0.602, 1.051] | 19,837 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,384 → 1,334 | 0.986× [0.762, 1.005] | 1,552 → 1,320 | 0.850× [0.772, 0.952] | 0,062 |
| INSERT batch, esecuzione · P95 | ms | 2,468 → 2,392 | 0.969× [0.924, 1.001] | 2,539 → 2,435 | 0.959× [0.941, 0.983] | 0,077 |
| INSERT batch, esecuzione · P99 | ms | 2,516 → 2,552 | 1.014× [0.949, 1.034] | 2,607 → 2,499 | 0.958× [0.932, 0.991] | 0,086 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 818,875 → 794,375 | 0.970× [0.951, 0.972] | 832,334 → 817,625 | 0.982× [0.963, 0.992] | 21,583 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,586 → 2,617 | 1.012× [0.939, 1.047] | 2,650 → 2,628 | 0.986× [0.916, 0.993] | 0,089 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 18,784 → 13,740 | 0.731× [0.689, 0.735] | 18,775 → 13,822 | 0.737× [0.730, 0.762] | 11,832 |
| UPDATE batch · P95 | ms | 21,286 → 16,656 | 0.782× [0.645, 0.805] | 21,219 → 16,393 | 0.761× [0.741, 0.837] | 14,996 |
| UPDATE batch · P99 | ms | 22,424 → 17,346 | 0.774× [0.572, 0.813] | 21,377 → 17,404 | 0.811× [0.703, 0.943] | 16,098 |
| UPDATE batch · minimo dei campioni | ms | 15,673 → 10,626 | 0.683× [0.604, 0.717] | 15,277 → 9,879 | 0.678× [0.622, 0.705] | 9,932 |
| UPDATE batch · massimo dei campioni | ms | 27,791 → 17,557 | 0.632× [0.602, 0.777] | 22,252 → 19,499 | 0.852× [0.765, 0.946] | 18,031 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 16,981 → 11,908 | 0.701× [0.653, 0.723] | 17,072 → 12,181 | 0.713× [0.708, 0.726] | 11,779 |
| UPDATE batch, commit e checkpoint · P95 | ms | 18,334 → 13,619 | 0.743× [0.603, 0.771] | 18,200 → 13,640 | 0.749× [0.702, 0.843] | 14,953 |
| UPDATE batch, commit e checkpoint · P99 | ms | 19,447 → 14,385 | 0.740× [0.505, 0.782] | 18,300 → 14,432 | 0.786× [0.624, 0.940] | 16,070 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,556 → 8,774 | 0.654× [0.545, 0.687] | 12,970 → 8,492 | 0.655× [0.585, 0.709] | 9,872 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 24,506 → 14,642 | 0.596× [0.529, 0.756] | 19,230 → 17,319 | 0.890× [0.752, 0.947] | 17,996 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,834 → 1,649 | 0.914× [0.856, 0.940] | 1,710 → 1,606 | 0.933× [0.894, 1.020] | 0,035 |
| UPDATE batch, esecuzione · P95 | ms | 3,021 → 3,048 | 1.011× [0.981, 1.013] | 3,048 → 3,007 | 0.987× [0.971, 0.999] | 0,054 |
| UPDATE batch, esecuzione · P99 | ms | 3,100 → 3,203 | 1.021× [0.986, 1.041] | 3,121 → 3,118 | 0.999× [0.984, 1.001] | 0,062 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 1,041 → 1,034 | 0.994× [0.947, 0.997] | 1,062 → 1,040 | 0.985× [0.974, 1.004] | 0,012 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 3,163 → 3,239 | 0.994× [0.992, 1.024] | 3,169 → 3,149 | 0.990× [0.986, 1.005] | 0,096 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 18,005 → 12,995 | 0.728× [0.682, 0.757] | 17,014 → 12,999 | 0.755× [0.746, 0.765] | 10,990 |
| DELETE singolo · P95 | ms | 19,714 → 14,884 | 0.756× [0.647, 0.795] | 19,674 → 14,856 | 0.753× [0.749, 0.835] | 15,863 |
| DELETE singolo · P99 | ms | 19,849 → 15,729 | 0.798× [0.391, 0.801] | 19,872 → 15,787 | 0.791× [0.739, 0.809] | 19,922 |
| DELETE singolo · minimo dei campioni | ms | 14,999 → 9,945 | 0.666× [0.530, 0.680] | 13,875 → 9,901 | 0.631× [0.497, 0.771] | 9,850 |
| DELETE singolo · massimo dei campioni | ms | 19,900 → 15,816 | 0.802× [0.381, 0.818] | 22,022 → 16,692 | 0.758× [0.722, 0.901] | 20,933 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,252 → 11,386 | 0.697× [0.679, 0.716] | 15,565 → 11,376 | 0.731× [0.723, 0.749] | 10,976 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,100 → 12,546 | 0.734× [0.586, 0.766] | 17,073 → 12,742 | 0.746× [0.720, 0.803] | 15,848 |
| DELETE singolo, commit e checkpoint · P99 | ms | 17,345 → 13,087 | 0.741× [0.357, 0.777] | 17,452 → 13,396 | 0.768× [0.702, 0.869] | 19,903 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 13,520 → 8,512 | 0.630× [0.525, 0.636] | 12,601 → 8,502 | 0.660× [0.446, 0.753] | 9,832 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,399 → 13,234 | 0.761× [0.357, 0.787] | 19,429 → 14,030 | 0.722× [0.658, 0.868] | 20,920 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 1,485 → 1,622 | 1.111× [0.856, 1.121] | 1,474 → 1,433 | 0.975× [0.958, 1.097] | 0,012 |
| DELETE singolo, esecuzione · P95 | ms | 2,691 → 2,784 | 1.035× [0.960, 1.042] | 2,761 → 2,630 | 0.953× [0.936, 0.981] | 0,017 |
| DELETE singolo, esecuzione · P99 | ms | 2,792 → 2,868 | 1.030× [0.949, 1.051] | 2,820 → 2,686 | 0.953× [0.948, 0.966] | 0,020 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 917,792 → 897,875 | 0.979× [0.932, 0.989] | 942,709 → 909,959 | 0.964× [0.959, 0.965] | 4,250 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,795 → 2,879 | 1.031× [0.968, 1.040] | 2,848 → 2,852 | 1.001× [0.926, 1.013] | 0,022 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 17,825 → 12,797 | 0.717× [0.702, 0.768] | 17,017 → 12,831 | 0.754× [0.734, 0.803] | 11,034 |
| INSERT singolo · P95 | ms | 19,567 → 14,705 | 0.752× [0.658, 0.816] | 19,648 → 14,769 | 0.752× [0.740, 0.790] | 15,946 |
| INSERT singolo · P99 | ms | 24,648 → 15,537 | 0.625× [0.409, 0.802] | 20,503 → 15,687 | 0.765× [0.697, 0.893] | 16,961 |
| INSERT singolo · minimo dei campioni | ms | 13,822 → 9,837 | 0.712× [0.624, 0.856] | 14,502 → 10,642 | 0.748× [0.716, 0.774] | 9,955 |
| INSERT singolo · massimo dei campioni | ms | 24,934 → 17,723 | 0.711× [0.396, 1.012] | 21,639 → 15,845 | 0.732× [0.663, 0.976] | 16,968 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,424 → 11,112 | 0.685× [0.672, 0.718] | 15,593 → 11,278 | 0.723× [0.714, 0.753] | 11,024 |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,190 → 12,591 | 0.732× [0.588, 0.762] | 17,106 → 12,731 | 0.741× [0.728, 0.803] | 15,929 |
| INSERT singolo, commit e checkpoint · P99 | ms | 23,579 → 13,266 | 0.563× [0.376, 0.805] | 18,932 → 13,698 | 0.719× [0.699, 0.925] | 16,946 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 12,517 → 9,044 | 0.682× [0.636, 0.784] | 12,340 → 8,631 | 0.699× [0.601, 0.733] | 9,934 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 23,772 → 15,626 | 0.652× [0.396, 0.985] | 19,140 → 14,332 | 0.749× [0.612, 0.916] | 16,950 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,293 → 1,460 | 1.124× [1.010, 1.153] | 1,315 → 1,288 | 0.980× [0.883, 1.251] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 2,411 → 2,479 | 1.033× [0.942, 1.055] | 2,481 → 2,379 | 0.957× [0.952, 0.989] | 0,022 |
| INSERT singolo, esecuzione · P99 | ms | 2,572 → 2,599 | 1.047× [0.938, 1.062] | 2,527 → 2,430 | 0.965× [0.961, 1.017] | 0,026 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 801,459 → 768,250 | 0.980× [0.952, 0.981] | 806,666 → 777,791 | 0.985× [0.961, 0.991] | 5,292 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,650 → 2,614 | 1.012× [0.906, 1.032] | 2,541 → 2,511 | 0.994× [0.970, 1.054] | 0,027 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 17,750 → 12,440 | 0.701× [0.665, 0.760] | 17,137 → 12,762 | 0.742× [0.735, 0.804] | 11,004 |
| UPDATE singolo · P95 | ms | 19,381 → 14,338 | 0.733× [0.612, 0.796] | 19,356 → 14,790 | 0.768× [0.727, 0.810] | 14,174 |
| UPDATE singolo · P99 | ms | 20,141 → 15,771 | 0.718× [0.435, 0.989] | 20,144 → 15,267 | 0.787× [0.691, 0.976] | 18,007 |
| UPDATE singolo · minimo dei campioni | ms | 14,754 → 9,748 | 0.707× [0.658, 0.726] | 14,736 → 10,524 | 0.714× [0.665, 0.778] | 9,951 |
| UPDATE singolo · massimo dei campioni | ms | 22,477 → 16,634 | 0.721× [0.441, 0.904] | 23,833 → 15,636 | 0.656× [0.604, 0.868] | 21,844 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,315 → 10,706 | 0.656× [0.639, 0.720] | 15,489 → 11,196 | 0.725× [0.710, 0.747] | 10,974 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,147 → 12,216 | 0.711× [0.546, 0.764] | 16,886 → 13,127 | 0.786× [0.698, 0.848] | 14,143 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 18,305 → 14,005 | 0.729× [0.390, 0.970] | 17,408 → 13,634 | 0.789× [0.673, 1.037] | 17,988 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 13,617 → 8,643 | 0.635× [0.547, 0.706] | 13,567 → 9,103 | 0.686× [0.621, 0.721] | 9,930 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 21,402 → 14,931 | 0.719× [0.409, 0.864] | 22,564 → 14,013 | 0.610× [0.590, 0.862] | 21,811 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,369 → 1,545 | 1.129× [0.994, 1.235] | 1,409 → 1,422 | 1.009× [0.911, 1.159] | 0,018 |
| UPDATE singolo, esecuzione · P95 | ms | 2,613 → 2,571 | 0.984× [0.965, 1.015] | 2,673 → 2,569 | 0.969× [0.959, 0.974] | 0,033 |
| UPDATE singolo, esecuzione · P99 | ms | 2,694 → 2,737 | 1.024× [0.957, 1.043] | 2,737 → 2,662 | 0.966× [0.939, 1.060] | 0,037 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 187,916 → 128,667 | 0.685× [0.433, 1.049] | 195,958 → 168,042 | 1.071× [0.707, 2.159] | 6,375 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,703 → 2,793 | 1.038× [0.958, 1.043] | 2,784 → 2,665 | 0.967× [0.897, 1.037] | 0,039 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,859 → 96,625 | 1.000× [0.996, 1.003] | 96,672 → 96,594 | 1.001× [0.999, 1.004] | 0,020 |
| File principale | MiB | 94,078 → 89,375 | 0.950× [0.950, 0.950] | 94,594 → 89,875 | 0.950× [0.950, 0.950] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,639 → 2,568 | 0.973× [0.973, 0.973] | 2,630 → 2,559 | 0.973× [0.973, 0.973] | 600,800 |
| Potenza media attribuita | W | 0,0439 → 0,0582 | 1.332× [1.033, 1.933] | 0,0450 → 0,0579 | 1.269× [1.203, 1.536] | 0,0066 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 11.374 → 9.047 | 0.795× [0.794, 0.797] | 11.356 → 9.157 | 0.806× [0.803, 0.824] | 7.775 |
| CPU di sistema | s | 1,327 → 1,373 | 1.039× [0.843, 1.079] | 1,395 → 1,332 | 0.955× [0.854, 1.031] | 0,350 |
| CPU totale | s | 2,154 → 2,193 | 1.019× [0.854, 1.058] | 2,244 → 2,134 | 0.951× [0.862, 1.016] | 0,401 |
| CPU utente | ms | 827,721 → 815,819 | 0.986× [0.871, 1.025] | 849,322 → 802,462 | 0.945× [0.873, 0.991] | 51,246 |
| Occupazione CPU del processo | % | 18,91 → 26,14 | 1.382× [1.280, 1.396] | 20,56 → 24,88 | 1.210× [1.182, 1.361] | 5,74 |
| RSS corrente a fine telemetria | MiB | 9,484 → 9,500 | 1.005× [0.997, 1.007] | 9,938 → 9,859 | 0.987× [0.984, 0.998] | 7,141 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 4 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 368,061 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 248,301 → 229,484 | 0.924× [0.924, 0.924] | 248,809 → 229,992 | 0.924× [0.924, 0.924] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 22,106 → 27,999 | 1.267× [1.207, 1.386] | 22,430 → 27,777 | 1.238× [1.177, 1.268] | 1,681 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 518,469 → 476,719 | 0.972× [0.791, 1.289] | 491,130 → 489,435 | 0.997× [0.898, 1.119] | 44,767 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 120 | 0.984× [0.976, 1.008] | 129 → 122 | 0.940× [0.922, 1.312] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,484 → 9,500 | 1.005× [0.997, 1.007] | 9,938 → 9,859 | 0.987× [0.984, 0.998] | 7,141 |
| Intervallo wall della telemetria | s | 11,232 → 8,196 | 0.730× [0.667, 0.766] | 11,093 → 8,280 | 0.746× [0.729, 0.786] | 6,979 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 50,95 → 64,66 | 1.269× [1.223, 1.334] | 51,14 → 64,11 | 1.275× [1.230, 1.284] | 86,97 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 145,62 → 147,74 | 1.026× [1.001, 1.027] | 145,48 → 147,07 | 1.009× [1.004, 1.014] | 49.541,00 |
| DELETE batch · frequenza di servizio | op/s | 37,72 → 44,83 | 1.187× [1.165, 1.238] | 37,84 → 44,65 | 1.191× [1.164, 1.201] | 86,81 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 50,59 → 65,72 | 1.299× [1.257, 1.330] | 50,75 → 67,33 | 1.305× [1.295, 1.404] | 88,53 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 239,24 → 245,56 | 1.034× [1.023, 1.040] | 240,45 → 246,18 | 1.023× [1.022, 1.024] | 17.397,01 |
| INSERT batch · frequenza di servizio | op/s | 41,77 → 51,84 | 1.245× [1.209, 1.267] | 41,86 → 52,90 | 1.245× [1.237, 1.322] | 88,06 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 51,39 → 64,84 | 1.278× [1.251, 1.293] | 50,43 → 66,11 | 1.292× [1.287, 1.397] | 86,81 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 144,22 → 148,58 | 1.039× [0.998, 1.043] | 144,14 → 147,90 | 1.029× [1.004, 1.041] | 30.322,10 |
| UPDATE batch · frequenza di servizio | op/s | 38,06 → 45,14 | 1.205× [1.174, 1.217] | 37,50 → 45,69 | 1.214× [1.200, 1.281] | 86,55 |
| Consolidamento | ms | 0 → 0 | — | 23,917 → 19,083 | 0.798× [0.796, 0.863] | 0 |
| Commit in preparazione | ms | 19,326 → 15,320 | 0.793× [0.763, 0.813] | 18,224 → 15,308 | 0.840× [0.831, 0.885] | 9,214 |
| Caricamento in preparazione | ms | 3,527 → 2,965 | 0.841× [0.668, 1.034] | 2,895 → 2,946 | 1.017× [1.011, 1.018] | 4,740 |
| Preparazione | ms | 47,505 → 40,191 | 0.846× [0.810, 0.874] | 67,569 → 59,547 | 0.897× [0.843, 0.971] | 23,018 |
| Apertura e schema in preparazione | ms | 24,640 → 21,877 | 0.865× [0.841, 0.960] | 23,897 → 22,206 | 1.045× [0.877, 1.120] | 9,115 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 63,15 → 89,70 | 1.371× [1.352, 1.511] | 59,89 → 89,45 | 1.508× [1.447, 1.520] | 90,04 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 186,81 → 194,67 | 1.051× [1.009, 1.054] | 190,54 → 194,22 | 1.026× [1.017, 1.028] | 86.862,11 |
| DELETE singolo · frequenza di servizio | op/s | 47,46 → 61,40 | 1.259× [1.258, 1.364] | 45,60 → 61,41 | 1.358× [1.316, 1.359] | 89,94 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 60,43 → 88,90 | 1.420× [1.374, 1.526] | 59,40 → 85,58 | 1.461× [1.434, 1.491] | 86,56 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 244,73 → 253,88 | 1.043× [1.019, 1.052] | 248,86 → 252,68 | 1.013× [1.011, 1.022] | 73.914,20 |
| INSERT singolo · frequenza di servizio | op/s | 48,57 → 65,84 | 1.318× [1.290, 1.400] | 47,98 → 63,93 | 1.347× [1.330, 1.367] | 86,45 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 62,42 → 84,39 | 1.352× [1.271, 1.458] | 60,41 → 89,29 | 1.480× [1.369, 1.490] | 92,34 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 205,33 → 209,93 | 1.029× [1.008, 1.031] | 206,20 → 208,33 | 1.016× [1.009, 1.023] | 48.158,89 |
| UPDATE singolo · frequenza di servizio | op/s | 47,88 → 60,06 | 1.252× [1.202, 1.332] | 46,72 → 62,68 | 1.342× [1.268, 1.345] | 92,15 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 26,268 → 22,301 | 0.849× [0.817, 0.850] | 26,292 → 22,308 | 0.848× [0.830, 0.850] | 11,429 |
| DELETE batch · P95 | ms | 27,446 → 23,335 | 0.850× [0.753, 0.889] | 27,914 → 23,399 | 0.838× [0.811, 0.887] | 11,991 |
| DELETE batch · minimo dei campioni | ms | 25,266 → 20,349 | 0.805× [0.761, 0.839] | 24,265 → 20,356 | 0.838× [0.821, 0.840] | 10,922 |
| DELETE batch · massimo dei campioni | ms | 29,117 → 23,337 | 0.825× [0.697, 0.971] | 27,949 → 24,002 | 0.859× [0.829, 0.891] | 13,139 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 19,370 → 15,472 | 0.796× [0.765, 0.804] | 19,389 → 15,522 | 0.797× [0.778, 0.802] | 11,409 |
| DELETE batch, commit e checkpoint · P95 | ms | 20,602 → 16,515 | 0.802× [0.685, 0.857] | 21,038 → 16,753 | 0.796× [0.744, 0.853] | 11,968 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 18,348 → 13,657 | 0.744× [0.684, 0.779] | 17,333 → 13,647 | 0.783× [0.761, 0.792] | 10,896 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 21,456 → 16,604 | 0.775× [0.624, 1.005] | 21,041 → 17,085 | 0.812× [0.770, 0.859] | 13,125 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 6,854 → 6,754 | 0.975× [0.971, 0.999] | 6,883 → 6,791 | 0.986× [0.986, 0.996] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 6,979 → 6,843 | 0.981× [0.976, 0.995] | 6,921 → 6,994 | 1.011× [0.983, 1.014] | 0,024 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 6,767 → 6,691 | 0.986× [0.976, 1.004] | 6,767 → 6,685 | 0.990× [0.975, 0.993] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,006 → 6,885 | 0.975× [0.899, 0.997] | 6,931 → 7,013 | 1.012× [0.987, 1.015] | 0,025 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 23,945 → 18,956 | 0.791× [0.790, 0.831] | 23,933 → 18,974 | 0.793× [0.759, 0.813] | 10,992 |
| INSERT batch · P95 | ms | 24,974 → 20,041 | 0.803× [0.799, 0.841] | 25,906 → 20,069 | 0.775× [0.773, 0.809] | 11,969 |
| INSERT batch · minimo dei campioni | ms | 21,975 → 17,984 | 0.787× [0.771, 0.818] | 22,906 → 16,989 | 0.747× [0.742, 0.806] | 10,002 |
| INSERT batch · massimo dei campioni | ms | 25,955 → 21,810 | 0.840× [0.750, 0.844] | 25,978 → 20,954 | 0.807× [0.776, 0.817] | 11,989 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 19,758 → 14,914 | 0.754× [0.753, 0.801] | 19,734 → 14,963 | 0.758× [0.715, 0.778] | 10,928 |
| INSERT batch, commit e checkpoint · P95 | ms | 20,812 → 15,957 | 0.769× [0.764, 0.813] | 21,692 → 16,023 | 0.739× [0.736, 0.769] | 11,911 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 17,859 → 13,962 | 0.746× [0.722, 0.783] | 18,654 → 12,921 | 0.699× [0.693, 0.762] | 9,942 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 21,771 → 17,747 | 0.815× [0.759, 0.821] | 21,824 → 16,919 | 0.775× [0.738, 0.788] | 11,948 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 4,172 → 4,066 | 0.976× [0.965, 0.979] | 4,145 → 4,056 | 0.979× [0.979, 0.980] | 0,058 |
| INSERT batch, esecuzione · P95 | ms | 4,213 → 4,112 | 0.979× [0.961, 0.983] | 4,252 → 4,106 | 0.975× [0.959, 0.988] | 0,070 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 4,084 → 3,998 | 0.986× [0.977, 0.998] | 4,082 → 3,991 | 0.982× [0.960, 0.982] | 0,022 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,260 → 4,130 | 0.970× [0.744, 0.972] | 4,284 → 4,183 | 0.966× [0.926, 0.994] | 0,072 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 26,498 → 22,234 | 0.839× [0.819, 0.841] | 26,527 → 21,597 | 0.814× [0.783, 0.849] | 11,096 |
| UPDATE batch · P95 | ms | 27,578 → 23,210 | 0.844× [0.814, 0.851] | 28,475 → 23,456 | 0.824× [0.822, 0.826] | 11,985 |
| UPDATE batch · minimo dei campioni | ms | 24,523 → 21,044 | 0.856× [0.828, 0.860] | 25,434 → 19,370 | 0.788× [0.689, 0.809] | 10,914 |
| UPDATE batch · massimo dei campioni | ms | 28,449 → 24,233 | 0.877× [0.767, 0.942] | 28,496 → 25,636 | 0.869× [0.852, 0.938] | 12,023 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 19,574 → 15,430 | 0.784× [0.767, 0.793] | 19,685 → 14,847 | 0.757× [0.722, 0.797] | 11,064 |
| UPDATE batch, commit e checkpoint · P95 | ms | 20,668 → 16,443 | 0.795× [0.764, 0.815] | 20,857 → 16,603 | 0.780× [0.766, 0.796] | 11,967 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 17,737 → 14,216 | 0.803× [0.768, 0.814] | 18,556 → 12,649 | 0.713× [0.589, 0.745] | 10,881 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 21,519 → 17,499 | 0.826× [0.773, 0.937] | 21,537 → 18,935 | 0.870× [0.800, 0.911] | 11,997 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 6,910 → 6,730 | 0.974× [0.963, 1.004] | 6,879 → 6,765 | 0.983× [0.964, 0.997] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 7,056 → 6,784 | 0.959× [0.944, 1.000] | 6,984 → 6,878 | 0.993× [0.981, 0.999] | 0,041 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,761 → 6,648 | 0.974× [0.971, 1.008] | 6,746 → 6,694 | 0.992× [0.968, 0.997] | 0,014 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 7,183 → 6,828 | 0.944× [0.762, 1.003] | 7,072 → 6,897 | 0.995× [0.653, 1.006] | 0,060 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 20,942 → 15,958 | 0.762× [0.725, 0.782] | 21,944 → 15,996 | 0.729× [0.727, 0.729] | 10,929 |
| DELETE singolo · P95 | ms | 21,969 → 17,924 | 0.817× [0.745, 0.817] | 24,885 → 17,056 | 0.683× [0.657, 0.819] | 12,000 |
| DELETE singolo · minimo dei campioni | ms | 19,791 → 14,856 | 0.733× [0.710, 0.756] | 19,945 → 13,967 | 0.700× [0.649, 0.742] | 9,939 |
| DELETE singolo · massimo dei campioni | ms | 22,875 → 17,940 | 0.784× [0.743, 1.050] | 27,858 → 20,007 | 0.717× [0.691, 0.852] | 12,207 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 15,706 → 10,781 | 0.685× [0.649, 0.719] | 16,678 → 10,903 | 0.653× [0.651, 0.660] | 10,921 |
| DELETE singolo, commit e checkpoint · P95 | ms | 16,765 → 12,675 | 0.756× [0.690, 0.813] | 19,481 → 11,944 | 0.607× [0.581, 0.773] | 11,990 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 14,579 → 9,690 | 0.642× [0.630, 0.671] | 14,686 → 8,990 | 0.616× [0.534, 0.665] | 9,928 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 17,574 → 12,866 | 0.778× [0.681, 1.068] | 22,560 → 14,578 | 0.646× [0.612, 0.818] | 12,193 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,284 → 5,135 | 0.969× [0.960, 0.986] | 5,232 → 5,155 | 0.979× [0.973, 0.985] | 0,012 |
| DELETE singolo, esecuzione · P95 | ms | 5,482 → 5,233 | 0.950× [0.944, 0.995] | 5,384 → 5,272 | 0.979× [0.965, 0.987] | 0,015 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,169 → 5,032 | 0.968× [0.956, 0.993] | 5,169 → 4,989 | 0.966× [0.956, 0.976] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 6,545 → 5,275 | 0.806× [0.729, 0.996] | 5,404 → 5,450 | 0.997× [0.979, 1.012] | 0,017 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 21,270 → 15,352 | 0.723× [0.719, 0.792] | 20,869 → 15,337 | 0.732× [0.724, 0.755] | 11,017 |
| INSERT singolo · P95 | ms | 21,342 → 16,386 | 0.769× [0.764, 0.804] | 21,433 → 16,500 | 0.767× [0.628, 0.815] | 11,991 |
| INSERT singolo · minimo dei campioni | ms | 18,383 → 13,621 | 0.777× [0.663, 0.785] | 19,247 → 14,243 | 0.740× [0.699, 0.783] | 9,995 |
| INSERT singolo · massimo dei campioni | ms | 21,480 → 16,393 | 0.761× [0.715, 0.769] | 23,411 → 20,105 | 0.859× [0.723, 0.864] | 12,062 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 17,214 → 11,431 | 0.663× [0.661, 0.746] | 16,892 → 11,388 | 0.673× [0.664, 0.700] | 11,002 |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,312 → 12,441 | 0.719× [0.715, 0.761] | 17,435 → 12,562 | 0.691× [0.568, 0.781] | 11,977 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 14,305 → 9,534 | 0.715× [0.623, 0.722] | 15,181 → 10,327 | 0.682× [0.628, 0.718] | 9,976 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 17,353 → 12,461 | 0.718× [0.714, 0.742] | 19,238 → 15,744 | 0.818× [0.667, 0.819] | 12,055 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 4,037 → 3,930 | 0.973× [0.966, 0.981] | 4,009 → 3,935 | 0.977× [0.974, 0.990] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 4,093 → 3,983 | 0.973× [0.971, 0.979] | 4,071 → 4,056 | 0.993× [0.989, 1.074] | 0,018 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 3,989 → 3,885 | 0.977× [0.969, 0.978] | 3,941 → 3,868 | 0.982× [0.973, 0.986] | 0,006 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 5,052 → 4,105 | 0.822× [0.673, 0.994] | 4,172 → 4,322 | 1.045× [1.031, 1.051] | 0,019 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 21,451 → 16,295 | 0.796× [0.740, 0.798] | 21,433 → 16,487 | 0.769× [0.764, 0.804] | 10,990 |
| UPDATE singolo · P95 | ms | 22,408 → 18,093 | 0.806× [0.773, 0.844] | 22,478 → 17,504 | 0.779× [0.778, 0.784] | 12,001 |
| UPDATE singolo · minimo dei campioni | ms | 14,823 → 10,778 | 0.737× [0.727, 0.822] | 15,648 → 10,796 | 0.693× [0.618, 0.799] | 10,018 |
| UPDATE singolo · massimo dei campioni | ms | 22,418 → 18,166 | 0.810× [0.806, 0.843] | 22,571 → 17,547 | 0.777× [0.750, 0.821] | 12,047 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,328 → 11,701 | 0.738× [0.673, 0.765] | 16,379 → 11,434 | 0.697× [0.695, 0.738] | 10,960 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,312 → 12,959 | 0.747× [0.711, 0.805] | 17,388 → 12,489 | 0.719× [0.714, 0.721] | 11,976 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 14,291 → 10,172 | 0.707× [0.701, 0.828] | 15,256 → 9,433 | 0.617× [0.613, 0.731] | 9,994 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 17,318 → 13,100 | 0.756× [0.752, 0.802] | 17,506 → 12,535 | 0.716× [0.689, 0.772] | 12,027 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 5,121 → 4,996 | 0.971× [0.962, 0.990] | 5,081 → 5,034 | 0.987× [0.976, 0.993] | 0,020 |
| UPDATE singolo, esecuzione · P95 | ms | 5,204 → 5,108 | 0.981× [0.978, 0.991] | 5,168 → 5,129 | 0.985× [0.979, 0.992] | 0,042 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 136,917 → 119,666 | 0.861× [0.649, 0.917] | 156 → 157,791 | 1.003× [0.998, 1.011] | 6,417 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,213 → 5,160 | 0.985× [0.982, 1.007] | 5,197 → 5,152 | 0.987× [0.985, 0.991] | 0,047 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,422 → 60,359 | 0.751× [0.742, 0.751] | 80,469 → 62,516 | 0.776× [0.776, 0.778] | 0,133 |
| File principale | MiB | 67,688 → 59,422 | 0.878× [0.878, 0.878] | 70,844 → 62,438 | 0.881× [0.881, 0.881] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,942 → 3,040 | 1.033× [1.033, 1.033] | 2,867 → 2,952 | 1.030× [1.030, 1.032] | 26,088 |
| Potenza media attribuita | W | 0,4537 → 0,5487 | 1.209× [1.199, 1.248] | 0,4534 → 0,5591 | 1.230× [1.220, 1.253] | 0,0063 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.581 → 1.985 | 0.772× [0.769, 0.787] | 2.583 → 2.006 | 0.778× [0.755, 0.792] | 1.537 |
| CPU di sistema | ms | 269,302 → 254,886 | 0.953× [0.931, 0.955] | 269,087 → 256,468 | 0.953× [0.950, 0.966] | 61,566 |
| CPU totale | ms | 990,831 → 971,327 | 0.973× [0.967, 0.993] | 993,613 → 965,795 | 0.976× [0.961, 0.982] | 74,762 |
| CPU utente | ms | 725,886 → 716,441 | 0.981× [0.981, 1.007] | 724,088 → 710,927 | 0.986× [0.964, 0.988] | 12,841 |
| Occupazione CPU del processo | % | 34,32 → 41,34 | 1.203× [1.172, 1.241] | 34,10 → 41,89 | 1.231× [1.221, 1.242] | 5,57 |
| RSS corrente a fine telemetria | MiB | 11,312 → 11,234 | 0.997× [0.869, 0.999] | 13,281 → 13,359 | 1.008× [1.002, 1.014] | 8,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 199,137 → 180,660 | 0.907× [0.907, 0.907] | 203,094 → 184,312 | 0.908× [0.908, 0.910] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 69,208 → 76,897 | 1.100× [1.099, 1.156] | 69,847 → 80,140 | 1.147× [1.128, 1.173] | 2,534 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,309 → 1,289 | 0.989× [0.979, 0.998] | 1,318 → 1,287 | 0.975× [0.969, 0.982] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 161 → 153 | 0.950× [0.614, 1.007] | 221 → 225 | 1.004× [1.000, 1.023] | 125 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,312 → 11,234 | 0.997× [0.869, 0.999] | 13,281 → 13,359 | 1.008× [1.002, 1.014] | 8,688 |
| Intervallo wall della telemetria | s | 2,877 → 2,349 | 0.825× [0.784, 0.825] | 2,907 → 2,300 | 0.793× [0.774, 0.804] | 1,367 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 17,37 → 19,81 | 1.139× [1.102, 1.214] | 18,40 → 19,80 | 1.076× [0.839, 1.093] | 85,92 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 15,79 → 16,34 | 1.035× [1.033, 1.037] | 15,61 → 16,11 | 1.034× [1.011, 1.056] | 97.694,41 |
| DELETE batch · frequenza di servizio | op/s | 8,27 → 8,99 | 1.082× [1.066, 1.114] | 8,51 → 8,88 | 1.040× [0.932, 1.073] | 85,83 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 18,02 → 19,22 | 1.088× [1.052, 1.136] | 17,77 → 19,78 | 1.092× [1.077, 1.113] | 85,13 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 28,93 → 30,00 | 1.037× [1.026, 1.045] | 28,68 → 29,48 | 1.019× [1.004, 1.053] | 31.304,46 |
| INSERT batch · frequenza di servizio | op/s | 11,12 → 11,67 | 1.068× [1.049, 1.092] | 11,01 → 11,84 | 1.075× [1.049, 1.076] | 84,92 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 17,69 → 19,68 | 1.136× [1.112, 1.146] | 17,90 → 20,07 | 1.117× [0.994, 1.122] | 86,12 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 15,80 → 16,36 | 1.032× [1.013, 1.061] | 16,02 → 16,39 | 1.023× [0.965, 1.029] | 27.735,15 |
| UPDATE batch · frequenza di servizio | op/s | 8,37 → 8,95 | 1.083× [1.058, 1.096] | 8,45 → 9,02 | 1.067× [0.979, 1.067] | 85,95 |
| Consolidamento | ms | 0 → 0 | — | 90,186 → 84,125 | 0.939× [0.921, 0.965] | 0 |
| Commit in preparazione | ms | 56,975 → 50,732 | 0.913× [0.888, 0.929] | 55,364 → 52,252 | 0.924× [0.818, 0.963] | 13,412 |
| Caricamento in preparazione | ms | 20,707 → 20,735 | 0.993× [0.961, 1.001] | 20,313 → 20,393 | 1.004× [0.987, 1.025] | 48,421 |
| Preparazione | ms | 101,129 → 91,078 | 0.895× [0.870, 0.913] | 185,951 → 174,187 | 0.930× [0.915, 0.937] | 70,226 |
| Apertura e schema in preparazione | ms | 24,977 → 20,110 | 0.805× [0.728, 0.825] | 23,500 → 20,776 | 0.884× [0.777, 0.933] | 8,363 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 56,92 → 78,51 | 1.375× [1.342, 2.187] | 34,50 → 38,48 | 1.009× [0.933, 1.186] | 87,96 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 22,03 → 22,87 | 1.038× [1.035, 1.044] | 21,91 → 22,47 | 1.024× [1.006, 1.046] | 106.352,81 |
| DELETE singolo · frequenza di servizio | op/s | 15,85 → 17,77 | 1.119× [1.103, 1.294] | 13,41 → 14,36 | 1.007× [1.004, 1.081] | 87,87 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 59,26 → 77,16 | 1.403× [1.283, 1.447] | 30,11 → 34,87 | 1.049× [0.991, 1.191] | 88,49 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 28,84 → 30,29 | 1.016× [1.011, 1.050] | 28,67 → 29,24 | 1.007× [0.974, 1.033] | 158.244,54 |
| INSERT singolo · frequenza di servizio | op/s | 19,39 → 21,75 | 1.128× [1.087, 1.149] | 14,63 → 15,90 | 1.040× [0.982, 1.091] | 88,43 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 60,50 → 83,62 | 1.357× [1.328, 1.417] | 61,14 → 83,09 | 0.913× [0.734, 1.359] | 84,19 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 32,08 → 33,94 | 1.048× [1.047, 1.067] | 32,20 → 33,97 | 1.026× [1.004, 1.086] | 103.896,10 |
| UPDATE singolo · frequenza di servizio | op/s | 21,13 → 24,14 | 1.142× [1.141, 1.153] | 21,48 → 24,11 | 0.982× [0.969, 1.123] | 84,11 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 120,426 → 111,567 | 0.927× [0.922, 0.937] | 119,222 → 111,691 | 0.961× [0.936, 1.084] | 11,947 |
| DELETE batch · minimo dei campioni | ms | 120,289 → 110,322 | 0.917× [0.903, 0.942] | 114,011 → 111,510 | 0.945× [0.917, 0.979] | 10,988 |
| DELETE batch · massimo dei campioni | ms | 122,060 → 112,450 | 0.928× [0.870, 0.935] | 121,142 → 114,539 | 0.945× [0.943, 1.188] | 11,986 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 57,615 → 50,108 | 0.870× [0.861, 0.903] | 54,582 → 50,370 | 0.927× [0.909, 1.231] | 11,938 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 56,153 → 49,397 | 0.885× [0.839, 0.916] | 51,860 → 49,765 | 0.900× [0.896, 0.960] | 10,977 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 58,528 → 51,645 | 0.887× [0.770, 0.904] | 56,849 → 51,933 | 0.936× [0.903, 1.439] | 11,978 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 63,519 → 61,362 | 0.966× [0.959, 0.968] | 63,898 → 61,744 | 0.965× [0.949, 0.996] | 0,008 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 62,355 → 60,652 | 0.973× [0.962, 0.989] | 62,762 → 61,317 | 0.977× [0.934, 0.990] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 64,136 → 61,640 | 0.961× [0.948, 0.973] | 64,639 → 62,765 | 0.960× [0.958, 0.983] | 0,013 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 92,879 → 84,703 | 0.920× [0.899, 0.942] | 90,844 → 84,618 | 0.912× [0.911, 0.931] | 11,992 |
| INSERT batch · minimo dei campioni | ms | 88,870 → 82,808 | 0.932× [0.909, 0.997] | 88,906 → 82,197 | 0.934× [0.895, 0.944] | 11,361 |
| INSERT batch · massimo dei campioni | ms | 94,872 → 87,718 | 0.935× [0.918, 0.968] | 92,803 → 85,651 | 0.942× [0.915, 1.045] | 12,948 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 58,240 → 51,179 | 0.881× [0.866, 0.924] | 56,839 → 50,719 | 0.884× [0.866, 0.892] | 11,968 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 54,982 → 49,683 | 0.904× [0.876, 1.000] | 54,265 → 48,531 | 0.922× [0.855, 0.929] | 11,319 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 59,098 → 53,195 | 0.930× [0.883, 0.993] | 57,744 → 52,448 | 0.935× [0.882, 1.050] | 12,924 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 34,639 → 33,124 | 0.959× [0.953, 0.977] | 34,641 → 33,845 | 0.977× [0.960, 0.989] | 0,027 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 33,887 → 33,030 | 0.975× [0.967, 0.993] | 34,004 → 33,665 | 0.965× [0.961, 0.991] | 0,023 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 35,458 → 33,834 | 0.958× [0.926, 0.982] | 36,143 → 34,218 | 0.976× [0.926, 1.036] | 0,046 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 120,011 → 111,718 | 0.918× [0.904, 0.942] | 118,210 → 111,698 | 0.945× [0.943, 0.974] | 11,944 |
| UPDATE batch · minimo dei campioni | ms | 116,389 → 110,299 | 0.940× [0.933, 0.949] | 117,562 → 108,290 | 0.921× [0.908, 0.948] | 10,946 |
| UPDATE batch · massimo dei campioni | ms | 122,159 → 113,146 | 0.912× [0.902, 0.945] | 119,127 → 112,479 | 0.960× [0.944, 1.139] | 12,016 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 56,558 → 50,403 | 0.891× [0.866, 0.902] | 55,582 → 50,764 | 0.925× [0.913, 0.932] | 11,927 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 55,869 → 48,946 | 0.889× [0.870, 0.894] | 55,313 → 47,481 | 0.858× [0.854, 0.923] | 10,909 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 57,871 → 52,124 | 0.869× [0.863, 0.912] | 56,739 → 51,203 | 0.906× [0.902, 1.157] | 12,000 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 63,876 → 61,353 | 0.962× [0.956, 0.984] | 62,814 → 60,934 | 0.977× [0.950, 0.991] | 0,035 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 61,725 → 60,697 | 0.986× [0.980, 0.999] | 61,724 → 60,809 | 0.982× [0.981, 0.994] | 0,015 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 64,288 → 61,366 | 0.959× [0.895, 0.980] | 62,896 → 61,824 | 0.984× [0.974, 1.123] | 0,056 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 62,911 → 56,018 | 0.890× [0.876, 0.906] | 62,907 → 57,020 | 0.906× [0.891, 1.138] | 11,986 |
| DELETE singolo · minimo dei campioni | ms | 62,799 → 55,863 | 0.905× [0.889, 0.915] | 57,938 → 56,813 | 0.981× [0.936, 1.020] | 11,011 |
| DELETE singolo · massimo dei campioni | ms | 64,918 → 56,957 | 0.877× [0.621, 0.907] | 102,789 → 98,017 | 0.937× [0.905, 1.053] | 12,073 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 17,275 → 12,757 | 0.738× [0.671, 0.765] | 18,044 → 13,624 | 0.834× [0.742, 1.517] | 11,981 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 17,071 → 12,181 | 0.729× [0.640, 0.735] | 12,751 → 13,022 | 1.021× [0.779, 1.292] | 11,002 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 18,361 → 13,038 | 0.710× [0.304, 0.741] | 56,170 → 51,557 | 0.887× [0.835, 1.111] | 12,066 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 45,825 → 43,520 | 0.961× [0.940, 0.976] | 46,132 → 43,997 | 0.974× [0.928, 0.987] | 0,006 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 45,129 → 42,955 | 0.970× [0.948, 0.981] | 44,863 → 43,421 | 0.968× [0.949, 0.997] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 46,557 → 44,748 | 0.953× [0.952, 0.982] | 46,616 → 46,108 | 0.989× [0.989, 0.999] | 0,019 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 51,309 → 45,719 | 0.886× [0.861, 0.930] | 52,179 → 46,716 | 0.975× [0.895, 1.184] | 11,964 |
| INSERT singolo · minimo dei campioni | ms | 49,927 → 45,605 | 0.903× [0.876, 0.939] | 50,973 → 45,600 | 0.942× [0.894, 1.018] | 9,992 |
| INSERT singolo · massimo dei campioni | ms | 53,373 → 46,606 | 0.873× [0.872, 0.893] | 100,939 → 96,325 | 0.938× [0.929, 0.971] | 11,979 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,512 → 13,076 | 0.726× [0.705, 0.794] | 17,677 → 14,009 | 1.141× [0.754, 1.494] | 11,958 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 15,764 → 11,726 | 0.690× [0.678, 0.818] | 17,026 → 12,572 | 0.765× [0.702, 1.120] | 9,983 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 18,462 → 13,540 | 0.733× [0.661, 0.753] | 64,795 → 60,503 | 0.897× [0.887, 0.941] | 11,974 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 34,667 → 32,720 | 0.977× [0.938, 0.984] | 34,840 → 33,632 | 0.983× [0.932, 1.029] | 0,005 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 34,278 → 32,525 | 0.979× [0.942, 0.994] | 33,946 → 33,145 | 0.976× [0.974, 1.025] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 34,798 → 33,992 | 0.989× [0.977, 0.998] | 35,622 → 35,821 | 1.018× [0.998, 1.024] | 0,009 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 62,799 → 55,839 | 0.897× [0.889, 0.901] | 60,924 → 54,824 | 0.963× [0.899, 1.038] | 11,979 |
| UPDATE singolo · minimo dei campioni | ms | 14,077 → 11,771 | 0.836× [0.542, 0.979] | 15,119 → 11,919 | 0.790× [0.694, 0.921] | 11,639 |
| UPDATE singolo · massimo dei campioni | ms | 65,079 → 58,118 | 0.871× [0.838, 0.917] | 63,642 → 57,725 | 1.022× [0.907, 1.184] | 12,012 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,115 → 11,931 | 0.732× [0.731, 0.786] | 15,681 → 11,736 | 0.855× [0.748, 1.682] | 11,969 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 13,921 → 11,607 | 0.834× [0.537, 0.942] | 14,906 → 11,093 | 0.717× [0.689, 1.677] | 11,623 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 17,669 → 13,695 | 0.709× [0.589, 0.833] | 18,478 → 13,680 | 1.024× [0.740, 1.645] | 12,005 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 46,145 → 43,907 | 0.962× [0.944, 0.963] | 46,178 → 44,043 | 0.975× [0.907, 0.989] | 0,009 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 159,458 → 162,833 | 1.035× [1.011, 1.048] | 207,542 → 205,208 | 0.989× [0.967, 1.077] | 7,166 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 47,217 → 44,319 | 0.945× [0.929, 0.949] | 46,791 → 44,053 | 0.974× [0.935, 1.002] | 0,012 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,859 → 80,812 | 0.834× [0.834, 0.834] | 130,516 → 112,797 | 0.864× [0.864, 0.885] | 1,195 |
| File principale | MiB | 91,266 → 77,828 | 0.853× [0.853, 0.853] | 120,938 → 106,156 | 0.878× [0.878, 0.878] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,674 → 3,762 | 1.024× [1.024, 1.032] | 3,248 → 3,256 | 1.002× [1.002, 1.002] | 0,399 |
| Potenza media attribuita | W | 1,0421 → 1,1280 | 1.056× [1.050, 1.094] | 1,0737 → 1,1138 | 1.013× [0.965, 1.037] | 0,0599 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 762 → 732 | 0.963× [0.914, 0.964] | 888 → 866 | 0.972× [0.949, 1.086] | 225 |
| CPU di sistema | ms | 244,762 → 207,977 | 0.853× [0.835, 0.862] | 277,804 → 252,537 | 0.909× [0.865, 0.960] | 8,062 |
| CPU totale | s | 1,288 → 1,241 | 0.967× [0.963, 0.969] | 1,367 → 1,311 | 0.960× [0.942, 0.967] | 0,026 |
| CPU utente | s | 1,037 → 1,030 | 0.993× [0.993, 0.997] | 1,093 → 1,059 | 0.969× [0.961, 0.972] | 0,019 |
| Occupazione CPU del processo | % | 78,71 → 82,18 | 1.041× [1.033, 1.063] | 80,55 → 82,73 | 0.989× [0.957, 1.027] | 12,06 |
| RSS corrente a fine telemetria | MiB | 25,484 → 25,562 | 1.005× [1.003, 1.006] | 25,625 → 25,828 | 1.008× [1.004, 1.009] | 23,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 335,285 → 292,797 | 0.873× [0.873, 0.880] | 392,793 → 345,617 | 0.880× [0.880, 0.880] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 201,484 → 193,960 | 0.946× [0.931, 0.964] | 231,504 → 218,017 | 0.923× [0.871, 0.942] | 2,037 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,721 → 1,702 | 0.985× [0.982, 0.991] | 1,824 → 1,766 | 0.969× [0.965, 0.976] | 0,014 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 809 → 812 | 1.004× [1.002, 1.010] | 793 → 802 | 1.008× [1.006, 1.011] | 993 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,484 → 25,562 | 1.005× [1.003, 1.006] | 25,625 → 25,828 | 1.008× [1.004, 1.009] | 23,641 |
| Intervallo wall della telemetria | s | 1,652 → 1,510 | 0.930× [0.906, 0.938] | 1,697 → 1,585 | 0.953× [0.934, 1.011] | 0,234 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,719 |
| Preparazione e interruzione del processo figlio | ms | 49,774 → 41,644 | 0.866× [0.837, 0.916] | 66,707 → 56,053 | 0.848× [0.820, 0.883] | 27,402 |
| Riapertura | µs | 266 → 267 | 1.005× [0.984, 1.015] | 260,792 → 262,083 | 1.009× [0.969, 1.034] | 569,334 |
| Preparazione | ms | 49,774 → 41,644 | 0.866× [0.837, 0.916] | 66,707 → 56,053 | 0.848× [0.820, 0.883] | 27,402 |
| Verifica dei risultati | µs | 271,709 → 274,292 | 0.995× [0.941, 1.010] | 334,833 → 339,583 | 1.018× [0.947, 1.029] | 186,334 |
| Durata totale del recupero nel processo padre | ms | 0,560 → 0,558 | 0.995× [0.964, 0.997] | 0,616 → 0,613 | 0.994× [0.982, 1.018] | 8,723 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 384 → 368 | 0.958× [0.958, 0.958] | 656 → 640 | 0.976× [0.976, 0.976] | 20 |
| File principale prima della riapertura | KiB | 384 → 368 | 0.958× [0.958, 0.958] | 656 → 640 | 0.976× [0.976, 0.976] | 20 |
| File principale | KiB | 384 → 368 | 0.958× [0.958, 0.958] | 656 → 640 | 0.976× [0.976, 0.976] | 20 |
| Picco RSS | MiB | 6,750 → 6,797 | 1.007× [1.007, 1.009] | 6,938 → 6,984 | 1.009× [1.004, 1.009] | 6,688 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1127 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 315 → 313 | 0.990× [0.947, 0.994] | 333 → 325 | 0.976× [0.970, 1.012] | 751 |
| CPU totale | ms | 0,569 → 0,566 | 0.995× [0.964, 0.995] | 0,625 → 0,620 | 0.992× [0.984, 1.020] | 1,074 |
| CPU utente | µs | 254 → 253 | 0.996× [0.992, 1.000] | 290 → 295 | 1.017× [0.993, 1.028] | 322 |
| Occupazione CPU del processo | % | 101,52 → 101,43 | 1.000× [0.998, 1.000] | 101,41 → 101,40 | 1.001× [0.998, 1.002] | 12,35 |
| RSS corrente a fine telemetria | MiB | 6,750 → 6,797 | 1.007× [1.007, 1.009] | 6,938 → 6,984 | 1.009× [1.004, 1.009] | 6,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,791 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 7,165 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 980,182 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 86 → 89 | 1.035× [1.034, 1.047] | 98 → 101 | 1.041× [1.020, 1.041] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [0.800, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,750 → 6,797 | 1.007× [1.007, 1.009] | 6,938 → 6,984 | 1.009× [1.004, 1.009] | 6,688 |
| Intervallo wall della telemetria | ms | 0,560 → 0,558 | 0.995× [0.964, 0.997] | 0,616 → 0,613 | 0.994× [0.982, 1.018] | 8,723 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,312 |
| Preparazione e interruzione del processo figlio | ms | 57,182 → 50,706 | 0.893× [0.887, 0.935] | 81,925 → 71,369 | 0.868× [0.831, 0.929] | 32,281 |
| Riapertura | µs | 268,792 → 267,084 | 0.994× [0.987, 1.011] | 268,625 → 272,917 | 0.997× [0.990, 1.020] | 582,250 |
| Preparazione | ms | 57,182 → 50,706 | 0.893× [0.887, 0.935] | 81,925 → 71,369 | 0.868× [0.831, 0.929] | 32,281 |
| Verifica dei risultati | ms | 1,690 → 1,660 | 0.994× [0.925, 1.063] | 1,911 → 1,952 | 0.996× [0.991, 1.039] | 1,612 |
| Durata totale del recupero nel processo padre | ms | 1,968 → 1,941 | 0.994× [0.932, 1.056] | 2,192 → 2,238 | 1.000× [0.990, 1.033] | 8,836 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,172 → 1,031 | 0.880× [0.880, 0.880] | 2,359 → 2,219 | 0.940× [0.940, 0.940] | 0,121 |
| File principale prima della riapertura | MiB | 1,172 → 1,031 | 0.880× [0.880, 0.880] | 2,359 → 2,219 | 0.940× [0.940, 0.940] | 0,121 |
| File principale | MiB | 1,172 → 1,031 | 0.880× [0.880, 0.880] | 2,359 → 2,219 | 0.940× [0.940, 0.940] | 0,121 |
| Picco RSS | MiB | 8,141 → 8,188 | 1.006× [1.004, 1.006] | 8,297 → 8,375 | 1.008× [1.008, 1.009] | 8,172 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,3302 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | ms | 0,554 → 0,540 | 0.996× [0.875, 1.219] | 0,589 → 0,603 | 1.088× [0.946, 1.149] | 1,001 |
| CPU totale | ms | 1,977 → 1,949 | 0.993× [0.931, 1.056] | 2,201 → 2,248 | 1.000× [0.991, 1.034] | 2,600 |
| CPU utente | ms | 1,423 → 1,412 | 0.992× [0.954, 1.004] | 1,650 → 1,615 | 0.997× [0.968, 1.007] | 1,599 |
| Occupazione CPU del processo | % | 100,48 → 100,44 | 1.000× [0.999, 1.000] | 100,39 → 100,46 | 1.001× [1.000, 1.001] | 29,42 |
| RSS corrente a fine telemetria | MiB | 8,141 → 8,188 | 1.006× [1.004, 1.006] | 8,297 → 8,375 | 1.008× [1.008, 1.009] | 8,141 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,768 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 7,073 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,918 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 175 → 178 | 1.017× [1.011, 1.017] | 185 → 190 | 1.022× [1.021, 1.027] | 179 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,141 → 8,188 | 1.006× [1.004, 1.006] | 8,297 → 8,375 | 1.008× [1.008, 1.009] | 8,172 |
| Intervallo wall della telemetria | ms | 1,968 → 1,941 | 0.994× [0.932, 1.056] | 2,192 → 2,238 | 1.000× [0.990, 1.033] | 8,836 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 18,065 → 14,956 | 0.828× [0.686, 1.168] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.083,85 → 9.328,53 | 1.028× [1.017, 1.031] | 6.852,34 → 6.807,45 | 0.993× [0.967, 1.012] | 8.876,56 |
| JOIN e aggregazione · frequenza di servizio | op/s | 4.885,70 → 5.217,96 | 1.068× [1.035, 1.095] | 3.871,69 → 4.054,80 | 1.052× [1.029, 1.057] | 5.341,64 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.951,21 → 4.876,16 | 0.998× [0.980, 1.017] | 4.260,19 → 4.215,11 | 0.989× [0.967, 0.994] | 4.523,05 |
| Commit in preparazione | ms | 17,630 → 13,472 | 0.765× [0.757, 0.769] | 16,610 → 12,586 | 0.755× [0.718, 0.806] | 7,600 |
| Caricamento in preparazione | ms | 1,578 → 1,603 | 1.015× [0.987, 1.024] | 1,586 → 1,568 | 0.993× [0.979, 0.999] | 0,536 |
| Preparazione | ms | 72,707 → 56,281 | 0.785× [0.756, 0.817] | 90,089 → 70,663 | 0.845× [0.765, 0.855] | 25,039 |
| Apertura e schema in preparazione | ms | 53,354 → 41,192 | 0.787× [0.746, 0.829] | 52,891 → 41,551 | 0.789× [0.773, 0.878] | 17,009 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 14.113,90 → 14.834,96 | 1.051× [1.020, 1.067] | 7.158,94 → 7.356,10 | 1.027× [1.012, 1.028] | 48.139,53 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.641,59 → 12.733,44 | 0.998× [0.985, 1.014] | 9.373,35 → 9.566,51 | 1.024× [0.994, 1.026] | 10.501,90 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 104,334 → 101,750 | 0.971× [0.969, 0.975] | 139,708 → 140,854 | 1.003× [1.000, 1.030] | 110,562 |
| Scansione completa · P95 | µs | 112,542 → 113,334 | 0.985× [0.962, 1.032] | 144,500 → 148,167 | 1.034× [0.991, 1.037] | 117,834 |
| Scansione completa · minimo dei campioni | µs | 103,375 → 100,833 | 0.979× [0.975, 0.984] | 137,541 → 139,083 | 1.008× [1.006, 1.031] | 108,792 |
| Scansione completa · massimo dei campioni | µs | 200,208 → 193,208 | 0.962× [0.945, 1.011] | 249,791 → 251,458 | 1.007× [0.936, 1.061] | 141,209 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 197,146 → 179,938 | 0.913× [0.877, 0.928] | 250,666 → 238,334 | 0.947× [0.945, 0.958] | 184,875 |
| JOIN e aggregazione · P95 | µs | 209,333 → 194,583 | 0.926× [0.891, 0.972] | 269,708 → 256,666 | 0.951× [0.936, 0.954] | 194,125 |
| JOIN e aggregazione · minimo dei campioni | µs | 194,042 → 175,917 | 0.907× [0.884, 0.929] | 247,667 → 234,084 | 0.948× [0.935, 0.962] | 183,292 |
| JOIN e aggregazione · massimo dei campioni | µs | 321,083 → 303,125 | 0.944× [0.936, 1.339] | 374,583 → 387,500 | 1.034× [0.984, 1.129] | 216,334 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 196,604 → 201,666 | 1.013× [0.986, 1.032] | 229,896 → 232,417 | 1.011× [1.005, 1.034] | 217,792 |
| Ordinamento non indicizzato · P95 | µs | 217,709 → 217,083 | 0.995× [0.989, 0.997] | 250,625 → 254,917 | 1.017× [0.992, 1.031] | 226,458 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 195,666 → 194,667 | 1.010× [0.979, 1.023] | 226,334 → 229,625 | 1.012× [1.012, 1.026] | 216,334 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 256 → 248,209 | 0.959× [0.951, 1.040] | 285,333 → 285,250 | 1.017× [0.971, 1.021] | 260,125 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 67 → 63,354 | 0.943× [0.938, 0.951] | 133,708 → 130,938 | 0.979× [0.975, 0.987] | 18,750 |
| JOIN di tre tabelle · P95 | µs | 78,625 → 77,708 | 0.988× [0.980, 1.027] | 149,291 → 149,708 | 1.002× [0.994, 1.044] | 29,500 |
| JOIN di tre tabelle · minimo dei campioni | µs | 61,459 → 58,791 | 0.957× [0.951, 0.965] | 129,417 → 126,541 | 0.977× [0.976, 0.978] | 18,292 |
| JOIN di tre tabelle · massimo dei campioni | µs | 144,333 → 134,709 | 0.932× [0.918, 1.043] | 219,041 → 213,042 | 0.971× [0.951, 0.983] | 42,958 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 76,500 → 76,124 | 0.996× [0.994, 1.015] | 104,166 → 102,834 | 0.976× [0.974, 1.008] | 91,625 |
| Funzione finestra di rango · P95 | µs | 84,584 → 85,375 | 1.020× [1.009, 1.021] | 112,833 → 111,208 | 0.981× [0.965, 1.021] | 110 |
| Funzione finestra di rango · minimo dei campioni | µs | 75,667 → 75,125 | 0.993× [0.990, 1.019] | 103,458 → 101,250 | 0.976× [0.975, 1.001] | 90,083 |
| Funzione finestra di rango · massimo dei campioni | µs | 107 → 100,250 | 1.001× [0.856, 1.010] | 131,917 → 125,667 | 0.958× [0.935, 0.997] | 134,542 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,578 → 0,562 | 0.973× [0.973, 0.973] | 1,094 → 1,078 | 0.986× [0.986, 0.986] | 0,027 |
| File principale | MiB | 0,578 → 0,562 | 0.973× [0.973, 0.973] | 1,094 → 1,078 | 0.986× [0.986, 0.986] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 0,9985 → 1,0160 | 1.032× [1.007, 1.038] | 0,6996 → 0,7096 | 1.015× [0.979, 1.024] | 0,9655 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 1,027 → 0,985 | 0.955× [0.910, 0.970] | 1,848 → 1,875 | 1.015× [0.995, 1.043] | 0,259 |
| CPU totale | ms | 14,579 → 14,228 | 0.957× [0.956, 0.982] | 18,888 → 18,583 | 0.984× [0.977, 1.001] | 14,060 |
| CPU utente | ms | 13,552 → 13,143 | 0.960× [0.957, 0.983] | 17,040 → 16,709 | 0.981× [0.975, 0.997] | 13,794 |
| Occupazione CPU del processo | % | 100,05 → 100,05 | 1.000× [0.982, 1.000] | 100,05 → 100,05 | 1.000× [1.000, 1.000] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,250 → 9,312 | 1.007× [0.998, 1.019] | 9,875 → 9,969 | 1.011× [1.008, 1.013] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,457 → 14,297 | 0.989× [0.987, 1.012] | 13,207 → 13,174 | 0.999× [0.980, 1.001] | 13,568 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 82 → 84 | 1.012× [1.012, 1.101] | 81 → 85 | 1.050× [1.049, 1.060] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,250 → 9,312 | 1.007× [0.998, 1.019] | 9,875 → 9,969 | 1.011× [1.008, 1.013] | 7,203 |
| Intervallo wall della telemetria | ms | 14,572 → 14,216 | 0.975× [0.956, 0.982] | 18,879 → 18,573 | 0.984× [0.977, 1.001] | 14,053 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 26,027 → 20,186 | 0.802× [0.773, 0.839] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.000,36 → 1.026,21 | 1.024× [1.020, 1.026] | 819,79 → 812,42 | 0.988× [0.988, 0.999] | 880,36 |
| JOIN e aggregazione · frequenza di servizio | op/s | 280,29 → 312,64 | 1.109× [1.105, 1.140] | 265,79 → 294,20 | 1.113× [1.096, 1.117] | 532,78 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 367,12 → 373,50 | 1.008× [1.007, 1.029] | 340,35 → 343,41 | 1.002× [0.993, 1.014] | 404,68 |
| Commit in preparazione | ms | 21,611 → 14,623 | 0.710× [0.674, 0.810] | 20,283 → 16,809 | 0.829× [0.813, 0.887] | 8,382 |
| Caricamento in preparazione | ms | 3,727 → 3,726 | 0.999× [0.983, 1.007] | 3,653 → 3,669 | 0.993× [0.931, 1.008] | 4,695 |
| Preparazione | ms | 78,237 → 62,098 | 0.794× [0.775, 0.853] | 103,648 → 82,272 | 0.813× [0.762, 0.818] | 31,002 |
| Apertura e schema in preparazione | ms | 53,609 → 43,812 | 0.813× [0.801, 0.859] | 53,672 → 40,954 | 0.762× [0.722, 0.813] | 17,925 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 11.484,63 → 12.803,38 | 1.114× [1.107, 1.125] | 6.288,48 → 6.495,92 | 1.034× [1.021, 1.058] | 40.548,62 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.639,90 → 12.008,24 | 1.037× [1.027, 1.042] | 8.747,16 → 8.847,51 | 1.020× [1.011, 1.025] | 9.811,44 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,963 → 0,939 | 0.975× [0.973, 0.979] | 1,187 → 1,186 | 1.004× [0.999, 1.011] | 1,101 |
| Scansione completa · minimo dei campioni | ms | 0,950 → 0,925 | 0.975× [0.965, 0.981] | 1,159 → 1,173 | 1.012× [1.008, 1.027] | 1,089 |
| Scansione completa · massimo dei campioni | ms | 1,224 → 1,239 | 0.999× [0.996, 1.012] | 1,481 → 1,537 | 1.019× [0.985, 1.043] | 1,364 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 3,545 → 3,175 | 0.902× [0.876, 0.906] | 3,732 → 3,369 | 0.898× [0.898, 0.908] | 1,882 |
| JOIN e aggregazione · minimo dei campioni | ms | 3,461 → 3,083 | 0.889× [0.880, 0.910] | 3,691 → 3,303 | 0.893× [0.891, 0.911] | 1,845 |
| JOIN e aggregazione · massimo dei campioni | ms | 3,723 → 3,369 | 0.908× [0.873, 0.939] | 3,925 → 3,616 | 0.921× [0.899, 0.922] | 1,909 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,713 → 2,671 | 0.989× [0.968, 0.996] | 2,941 → 2,918 | 0.990× [0.975, 1.007] | 2,454 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,644 → 2,607 | 0.976× [0.967, 1.002] | 2,864 → 2,847 | 1.002× [0.994, 1.006] | 2,436 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,789 → 2,756 | 0.988× [0.977, 0.997] | 3,033 → 3,036 | 1.001× [0.992, 1.016] | 2,605 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 79,520 → 70,416 | 0.900× [0.886, 0.923] | 150,958 → 142,292 | 0.940× [0.936, 0.987] | 20,750 |
| JOIN di tre tabelle · minimo dei campioni | µs | 65 → 55,292 | 0.851× [0.851, 0.910] | 131,292 → 125,250 | 0.977× [0.934, 0.991] | 16,875 |
| JOIN di tre tabelle · massimo dei campioni | µs | 152,083 → 144,209 | 0.948× [0.862, 0.978] | 223,125 → 213,750 | 0.954× [0.912, 0.969] | 42,917 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 83,270 → 81,479 | 0.964× [0.957, 0.979] | 111,626 → 108,750 | 0.978× [0.974, 0.983] | 94,875 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,708 → 78,625 | 0.978× [0.956, 0.988] | 107,292 → 105,417 | 0.989× [0.965, 0.990] | 91,375 |
| Funzione finestra di rango · massimo dei campioni | µs | 101,292 → 96 | 0.939× [0.935, 0.982] | 135,417 → 128,916 | 0.952× [0.920, 0.992] | 136,583 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,375 → 1,234 | 0.898× [0.898, 0.898] | 2,812 → 2,672 | 0.950× [0.950, 0.950] | 0,129 |
| File principale | MiB | 1,375 → 1,234 | 0.898× [0.898, 0.898] | 2,812 → 2,672 | 0.950× [0.950, 0.950] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,545 → 2,456 | 0.965× [0.965, 0.965] | 1,244 → 1,135 | 0.912× [0.912, 0.912] | 0 |
| Potenza media attribuita | W | 1,4000 → 1,4111 | 1.007× [1.002, 1.011] | 1,3618 → 1,3631 | 0.997× [0.996, 1.002] | 1,1224 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.125] | 16 → 16 | 1.000× [1.000, 1.000] | 0 |
| CPU di sistema | ms | 11,824 → 10,612 | 0.892× [0.882, 0.908] | 12,629 → 11,667 | 0.921× [0.920, 0.938] | 0,513 |
| CPU totale | ms | 63,771 → 59,958 | 0.949× [0.933, 0.950] | 69,477 → 66,388 | 0.962× [0.952, 0.965] | 49,645 |
| CPU utente | ms | 51,916 → 49,346 | 0.959× [0.944, 0.962] | 56,793 → 54,558 | 0.967× [0.958, 0.975] | 49,132 |
| Occupazione CPU del processo | % | 98,56 → 98,51 | 0.999× [0.999, 1.000] | 98,69 → 98,69 | 1.000× [1.000, 1.000] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,328 → 11,328 | 1.001× [0.996, 1.007] | 13,031 → 13,125 | 1.010× [1.004, 1.011] | 9,328 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,500 → 3,031 | 0.866× [0.866, 0.866] | 3,500 → 3,031 | 0.866× [0.866, 0.866] | 0 |
| Velocità di scrittura attribuita | MiB/s | 54,095 → 49,792 | 0.913× [0.911, 0.928] | 49,715 → 45,060 | 0.901× [0.897, 0.910] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 90,435 → 85,908 | 0.952× [0.944, 0.956] | 95,824 → 91,699 | 0.958× [0.954, 0.961] | 55,713 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 128 → 130 | 1.008× [0.977, 1.040] | 126 → 132 | 1.048× [1.008, 1.089] | 163 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,328 → 11,328 | 1.001× [0.996, 1.007] | 13,031 → 13,125 | 1.010× [1.004, 1.011] | 9,328 |
| Intervallo wall della telemetria | ms | 64,701 → 60,879 | 0.949× [0.933, 0.951] | 70,401 → 67,272 | 0.961× [0.952, 0.965] | 49,636 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 93,699 → 84,869 | 0.915× [0.901, 0.939] | 0 |
| Scansione completa · frequenza di servizio | op/s | 92,10 → 95,27 | 1.036× [0.995, 1.048] | 76,22 → 78,23 | 1.026× [1.001, 1.036] | 87,88 |
| JOIN e aggregazione · frequenza di servizio | op/s | 33,00 → 39,14 | 1.188× [1.182, 1.195] | 31,29 → 36,30 | 1.160× [1.143, 1.176] | 41,96 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,16 → 43,45 | 1.010× [0.993, 1.010] | 39,41 → 40,10 | 1.015× [1.011, 1.018] | 29,23 |
| Commit in preparazione | ms | 57,897 → 51,942 | 0.897× [0.864, 0.934] | 60,648 → 52,005 | 0.857× [0.826, 0.867] | 15,042 |
| Caricamento in preparazione | ms | 21,819 → 22,067 | 1.011× [1.009, 1.024] | 24,076 → 21,905 | 0.913× [0.818, 0.978] | 48,824 |
| Preparazione | ms | 132,797 → 117,503 | 0.883× [0.875, 0.901] | 234,042 → 205,373 | 0.876× [0.856, 0.879] | 80,134 |
| Apertura e schema in preparazione | ms | 52,625 → 43,365 | 0.824× [0.782, 0.857] | 56,955 → 45,514 | 0.837× [0.737, 0.841] | 17,333 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 7.308,18 → 7.881,75 | 1.078× [1.063, 1.098] | 4.564,47 → 4.710,19 | 1.015× [1.010, 1.284] | 22.471,74 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.437,83 → 10.474,20 | 0.977× [0.968, 1.007] | 7.842,30 → 8.000,90 | 1.020× [0.971, 1.065] | 7.761,97 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,980 → 10,667 | 0.971× [0.962, 0.999] | 13,170 → 12,141 | 0.924× [0.896, 1.021] | 10,910 |
| Scansione completa · minimo dei campioni | ms | 9,610 → 9,463 | 0.985× [0.963, 1.011] | 11,952 → 12,046 | 1.011× [1.003, 1.014] | 10,474 |
| Scansione completa · massimo dei campioni | ms | 11,983 → 11,359 | 0.944× [0.941, 1.007] | 14,391 → 13,949 | 0.987× [0.969, 1.000] | 12,828 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 30,363 → 25,638 | 0.844× [0.840, 0.845] | 31,940 → 27,417 | 0.858× [0.849, 0.876] | 23,761 |
| JOIN e aggregazione · minimo dei campioni | ms | 30,036 → 25,254 | 0.837× [0.830, 0.841] | 31,696 → 27,226 | 0.856× [0.856, 0.873] | 23,708 |
| JOIN e aggregazione · massimo dei campioni | ms | 30,515 → 25,754 | 0.844× [0.840, 0.853] | 32,112 → 27,756 | 0.872× [0.846, 0.876] | 24,035 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 23,146 → 23,032 | 0.994× [0.985, 1.008] | 25,428 → 24,797 | 0.974× [0.963, 0.977] | 34,263 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,262 → 22,224 | 0.998× [0.983, 1.017] | 24,481 → 24,380 | 1.002× [0.991, 1.003] | 33,755 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 24,028 → 23,849 | 0.994× [0.987, 0.996] | 26,142 → 25,674 | 0.989× [0.973, 1.002] | 34,828 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 123,333 → 108,417 | 0.898× [0.879, 0.953] | 206,292 → 189,750 | 0.920× [0.739, 1.029] | 46,709 |
| JOIN di tre tabelle · minimo dei campioni | µs | 120,333 → 101,292 | 0.870× [0.842, 0.877] | 194,542 → 178,125 | 0.924× [0.828, 0.928] | 36,709 |
| JOIN di tre tabelle · massimo dei campioni | µs | 175,625 → 168,791 | 0.975× [0.957, 1.014] | 256,416 → 258,625 | 0.996× [0.777, 1.094] | 51,291 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 92,916 → 93,708 | 1.031× [0.982, 1.076] | 126,833 → 124,875 | 0.985× [0.936, 1.050] | 123,541 |
| Funzione finestra di rango · minimo dei campioni | µs | 91,667 → 90,750 | 0.990× [0.962, 1.075] | 123,333 → 119,375 | 0.968× [0.913, 1.051] | 115,375 |
| Funzione finestra di rango · massimo dei campioni | µs | 100,291 → 103,875 | 1.007× [0.937, 1.101] | 133,667 → 132,458 | 0.987× [0.966, 0.993] | 143,250 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,391 → 8,047 | 0.857× [0.857, 0.857] | 20,078 → 18,734 | 0.933× [0.933, 0.933] | 1,199 |
| File principale | MiB | 9,391 → 8,047 | 0.857× [0.857, 0.857] | 20,078 → 18,734 | 0.933× [0.933, 0.933] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,434 → 1,651 | 1.152× [1.152, 1.152] | 0,671 → 0,709 | 1.058× [1.058, 1.058] | 3,987 |
| Potenza media attribuita | W | 1,3829 → 1,3685 | 0.993× [0.983, 0.998] | 1,3372 → 1,3326 | 0.994× [0.993, 0.997] | 1,3739 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 17 | 1.133× [1.067, 1.867] | 18 → 17 | 0.944× [0.727, 1.188] | 8 |
| CPU di sistema | ms | 31,980 → 28,873 | 0.902× [0.895, 0.947] | 34,662 → 31,326 | 0.901× [0.890, 0.979] | 13,289 |
| CPU totale | ms | 218,601 → 203,164 | 0.929× [0.924, 0.938] | 238,434 → 220,870 | 0.928× [0.923, 0.935] | 235,135 |
| CPU utente | ms | 186,596 → 174,238 | 0.934× [0.929, 0.937] | 204,441 → 189,531 | 0.927× [0.926, 0.934] | 221,949 |
| Occupazione CPU del processo | % | 98,31 → 98,32 | 1.000× [0.999, 1.001] | 98,44 → 98,45 | 1.000× [0.996, 1.001] | 99,28 |
| RSS corrente a fine telemetria | MiB | 35,828 → 35,953 | 1.003× [1.002, 1.007] | 36,281 → 28,797 | 0.792× [0.792, 1.006] | 26,547 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 13,465 → 13,289 | 0.987× [0.987, 0.987] | 13,465 → 13,289 | 0.987× [0.987, 0.987] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 60,568 → 64,260 | 1.061× [1.052, 1.069] | 55,647 → 59,248 | 1.065× [1.056, 1.066] | 20,188 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 306,643 → 283,000 | 0.922× [0.922, 0.924] | 324,269 → 298,894 | 0.924× [0.920, 0.928] | 325,381 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.719 → 1.728 | 1.005× [1.003, 1.007] | 1.725 → 983 | 0.570× [0.569, 1.007] | 1.176 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 36,828 → 36,797 | 0.999× [0.998, 1.001] | 37,250 → 28,797 | 0.773× [0.772, 1.003] | 26,547 |
| Intervallo wall della telemetria | ms | 222,310 → 206,803 | 0.930× [0.923, 0.938] | 241,968 → 224,294 | 0.927× [0.926, 0.934] | 236,834 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,000 → 11,866 | 0.595× [0.593, 0.622] | 0 |
| Commit in preparazione | ms | 17,223 → 14,559 | 0.805× [0.781, 0.879] | 17,025 → 14,501 | 0.837× [0.771, 0.854] | 8,905 |
| Caricamento in preparazione | ms | 2,384 → 2,430 | 1.046× [0.952, 1.138] | 2,177 → 2,048 | 0.930× [0.896, 1.143] | 1,267 |
| Preparazione | ms | 44,461 → 37,937 | 0.866× [0.850, 0.867] | 64,923 → 48,571 | 0.750× [0.667, 0.768] | 19,560 |
| Apertura e schema in preparazione | ms | 24,557 → 21,491 | 0.885× [0.850, 0.888] | 25,757 → 20,155 | 0.770× [0.641, 0.817] | 9,388 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 2.989,16 → 3.345,00 | 1.119× [1.026, 1.152] | 3.274,46 → 3.359,26 | 1.052× [1.012, 1.085] | 17.126,33 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.486,53 → 2.805,52 | 1.119× [1.033, 1.141] | 2.737,33 → 2.828,61 | 1.037× [1.018, 1.100] | 8.755,38 |
| Chiave TEXT presente · frequenza di servizio | op/s | 32.993,71 → 32.971,51 | 0.999× [0.969, 1.031] | 32.350,70 → 33.475,59 | 1.011× [1.003, 1.045] | 166.899,77 |
| Chiave TEXT assente · frequenza di servizio | op/s | 60.409,38 → 61.365,58 | 0.979× [0.949, 1.033] | 61.362,15 → 62.985,46 | 1.026× [1.003, 1.039] | 230.239,68 |
| Intervallo TEXT · frequenza di servizio | op/s | 14.038,06 → 14.467,58 | 1.013× [1.011, 1.043] | 14.202,52 → 14.385,74 | 1.013× [1.013, 1.026] | 61.798,51 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 64,77 → 88,21 | 1.364× [1.362, 1.368] | 63,59 → 87,98 | 1.393× [1.360, 1.427] | 83,25 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 336,75 → 394,77 | 1.193× [1.146, 1.225] | 363,52 → 402,11 | 1.160× [1.051, 1.165] | 53.963,86 |
| UPDATE TEXT · frequenza di servizio | op/s | 53,91 → 71,71 | 1.330× [1.323, 1.343] | 54,32 → 72,33 | 1.352× [1.327, 1.356] | 83,10 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 325,770 → 293,166 | 0.900× [0.851, 0.965] | 299,083 → 289,708 | 0.969× [0.931, 0.998] | 58,104 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 390,917 → 339,375 | 0.868× [0.844, 1.094] | 347,917 → 342,375 | 0.903× [0.848, 0.993] | 63,709 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 451,542 → 405,125 | 0.897× [0.854, 1.073] | 420,333 → 349,625 | 0.843× [0.711, 0.928] | 66,667 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 319,583 → 291,041 | 0.911× [0.898, 0.969] | 293,834 → 287,250 | 0.978× [0.934, 0.999] | 53,292 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 455,625 → 423,125 | 0.929× [0.884, 1.111] | 458,708 → 362,209 | 0.805× [0.675, 0.844] | 71,167 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 391,062 → 348,666 | 0.884× [0.883, 0.954] | 356,521 → 351,042 | 0.985× [0.911, 0.992] | 112,666 |
| LIKE TEXT non indicizzato · P95 | µs | 465,584 → 404,333 | 0.887× [0.868, 1.065] | 420,334 → 410,250 | 0.902× [0.850, 0.984] | 123,084 |
| LIKE TEXT non indicizzato · P99 | µs | 556,459 → 429,958 | 0.823× [0.735, 1.105] | 511,291 → 421,042 | 0.823× [0.713, 0.937] | 136,125 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 381,625 → 346,875 | 0.915× [0.899, 0.962] | 353,459 → 348,541 | 0.992× [0.912, 0.993] | 109,250 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 592,875 → 527,583 | 0.884× [0.881, 1.846] | 565,292 → 456 | 0.834× [0.687, 0.924] | 155,542 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 28,875 → 28,708 | 0.994× [0.991, 1.009] | 28,416 → 28,583 | 1.007× [1.003, 1.009] | 5,708 |
| Chiave TEXT presente · P95 | µs | 33,709 → 33,875 | 1.014× [0.956, 1.084] | 33,833 → 33,375 | 1.005× [0.858, 1.008] | 6,458 |
| Chiave TEXT presente · P99 | µs | 48,750 → 45,667 | 0.987× [0.839, 1.140] | 52,792 → 38,791 | 0.914× [0.585, 1.067] | 8,583 |
| Chiave TEXT presente · minimo dei campioni | µs | 28,458 → 28,333 | 0.996× [0.990, 1.009] | 28,041 → 28,208 | 1.009× [1.001, 1.013] | 5,417 |
| Chiave TEXT presente · massimo dei campioni | µs | 140,375 → 139,541 | 1.072× [0.863, 1.209] | 182,708 → 119,833 | 0.869× [0.612, 0.929] | 25,041 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 11,208 → 11,209 | 1.000× [0.989, 1.019] | 11,167 → 11,250 | 1.007× [1.007, 1.019] | 4,209 |
| Chiave TEXT assente · P95 | µs | 13,458 → 13,667 | 1.019× [0.965, 1.143] | 13,833 → 13,333 | 0.920× [0.837, 1.025] | 4,583 |
| Chiave TEXT assente · P99 | µs | 17,291 → 18,958 | 1.096× [1.015, 1.170] | 18,208 → 17,166 | 0.983× [0.725, 1.007] | 5,291 |
| Chiave TEXT assente · minimo dei campioni | µs | 11 → 11,042 | 1.004× [0.992, 1.019] | 10,917 → 11,083 | 1.015× [1.000, 1.023] | 4,125 |
| Chiave TEXT assente · massimo dei campioni | µs | 497,583 → 463,833 | 1.112× [0.848, 1.183] | 506,708 → 445,333 | 0.913× [0.879, 1.003] | 8,833 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 66,938 → 65,146 | 0.976× [0.936, 0.977] | 65,876 → 65,480 | 0.991× [0.945, 0.997] | 15,834 |
| Intervallo TEXT · P95 | µs | 81,750 → 80,959 | 1.051× [0.990, 1.086] | 82,166 → 80,416 | 0.990× [0.929, 1.078] | 17,333 |
| Intervallo TEXT · P99 | µs | 105,334 → 95,833 | 1.020× [0.822, 1.053] | 100,625 → 86,083 | 0.914× [0.822, 1.025] | 25,083 |
| Intervallo TEXT · minimo dei campioni | µs | 65,334 → 64,084 | 0.981× [0.972, 0.983] | 64,542 → 64,375 | 0.997× [0.991, 1.001] | 15,084 |
| Intervallo TEXT · massimo dei campioni | µs | 121,458 → 114,834 | 0.965× [0.919, 1.152] | 116,500 → 101,833 | 0.847× [0.777, 0.962] | 27,041 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 18,725 → 13,914 | 0.743× [0.738, 0.768] | 17,972 → 13,851 | 0.738× [0.723, 0.772] | 11,968 |
| UPDATE TEXT · P95 | ms | 20,831 → 15,966 | 0.768× [0.762, 0.775] | 20,840 → 15,844 | 0.760× [0.759, 0.760] | 12,116 |
| UPDATE TEXT · P99 | ms | 21,831 → 16,894 | 0.774× [0.745, 0.805] | 22,762 → 16,775 | 0.739× [0.737, 0.765] | 15,961 |
| UPDATE TEXT · minimo dei campioni | ms | 15,854 → 10,978 | 0.690× [0.651, 0.696] | 15,920 → 10,948 | 0.689× [0.686, 0.744] | 9,989 |
| UPDATE TEXT · massimo dei campioni | ms | 24,781 → 17,768 | 0.717× [0.709, 0.731] | 22,948 → 17,638 | 0.747× [0.736, 0.999] | 18,709 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 15,338 → 11,342 | 0.737× [0.736, 0.739] | 15,776 → 11,452 | 0.719× [0.690, 0.737] | 11,947 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,922 → 12,601 | 0.746× [0.745, 0.754] | 16,685 → 12,677 | 0.752× [0.740, 0.767] | 12,096 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 19,544 → 12,938 | 0.683× [0.617, 0.765] | 17,754 → 12,882 | 0.736× [0.702, 0.775] | 15,955 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 13,213 → 9,054 | 0.685× [0.655, 0.685] | 13,228 → 9,415 | 0.671× [0.659, 0.719] | 9,968 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 21,312 → 13,600 | 0.626× [0.605, 0.680] | 20,918 → 13,307 | 0.629× [0.610, 0.983] | 18,686 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,655 → 2,354 | 0.872× [0.838, 0.895] | 2,507 → 2,253 | 0.905× [0.879, 0.973] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 5,015 → 4,575 | 0.905× [0.884, 0.931] | 4,903 → 4,537 | 0.921× [0.893, 0.946] | 0,028 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,585 → 5,133 | 0.919× [0.908, 0.971] | 5,506 → 5,136 | 0.933× [0.869, 0.933] | 0,040 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,481 → 1,446 | 0.981× [0.960, 0.985] | 1,455 → 1,442 | 0.989× [0.975, 1.009] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,677 → 5,402 | 0.951× [0.923, 0.977] | 5,674 → 5,334 | 0.940× [0.915, 0.972] | 0,050 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,891 → 10,469 | 1.058× [0.961, 1.058] | 10,609 → 10,766 | 1.015× [0.950, 1.032] | 0,266 |
| File principale | MiB | 9,859 → 9,844 | 0.998× [0.998, 0.998] | 10,484 → 10,141 | 0.967× [0.967, 0.967] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,160 → 4,008 | 0.963× [0.963, 0.967] | 3,963 → 3,940 | 0.994× [0.994, 0.994] | 14,113 |
| Potenza media attribuita | W | 0,1170 → 0,1667 | 1.425× [1.354, 1.487] | 0,1236 → 0,1691 | 1.440× [1.258, 1.481] | 0,0330 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.839 → 1.428 | 0.776× [0.774, 0.780] | 1.840 → 1.431 | 0.778× [0.776, 0.778] | 1.241 |
| CPU di sistema | ms | 222,103 → 184,956 | 0.784× [0.783, 0.854] | 204,689 → 179,022 | 0.839× [0.824, 0.961] | 50,833 |
| CPU totale | ms | 494,027 → 421,128 | 0.844× [0.824, 0.872] | 461,158 → 414,314 | 0.876× [0.869, 0.959] | 83,132 |
| CPU utente | ms | 268,498 → 236,172 | 0.886× [0.857, 0.897] | 256,469 → 235,292 | 0.907× [0.905, 0.958] | 32,299 |
| Occupazione CPU del processo | % | 25,21 → 28,81 | 1.108× [1.095, 1.143] | 23,82 → 28,06 | 1.168× [1.139, 1.280] | 6,78 |
| RSS corrente a fine telemetria | MiB | 9,703 → 9,672 | 1.005× [0.981, 1.006] | 9,750 → 9,750 | 1.000× [0.995, 1.002] | 7,734 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 41,016 → 39,453 | 0.962× [0.962, 0.966] | 41,551 → 39,957 | 0.962× [0.962, 0.962] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 20,990 → 26,518 | 1.263× [1.261, 1.284] | 21,457 → 27,065 | 1.282× [1.260, 1.284] | 2,370 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 231,323 → 243,695 | 1.087× [1.031, 1.118] | 239,186 → 249,620 | 1.080× [0.942, 1.130] | 40,460 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 78 → 86 | 1.062× [0.859, 1.265] | 70 → 88 | 1.156× [1.114, 1.257] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,703 → 9,672 | 1.005× [0.981, 1.006] | 9,750 → 9,750 | 1.000× [0.995, 1.002] | 7,734 |
| Intervallo wall della telemetria | s | 1,954 → 1,488 | 0.761× [0.752, 0.763] | 1,937 → 1,476 | 0.750× [0.749, 0.763] | 1,233 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 38,008 → 11,383 | 0.285× [0.274, 0.335] | 0 |
| Commit in preparazione | ms | 30,920 → 25,354 | 0.821× [0.776, 0.852] | 28,478 → 25,882 | 0.888× [0.867, 0.909] | 16,483 |
| Caricamento in preparazione | ms | 12,643 → 12,215 | 1.005× [0.956, 1.208] | 12,108 → 12,599 | 1.042× [0.979, 1.052] | 11,453 |
| Preparazione | ms | 69,216 → 58,354 | 0.840× [0.813, 0.921] | 103,371 → 72,608 | 0.716× [0.691, 0.740] | 37,237 |
| Apertura e schema in preparazione | ms | 25,621 → 20,864 | 0.806× [0.767, 0.862] | 23,801 → 21,741 | 0.932× [0.913, 1.226] | 9,288 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 334,92 → 347,87 | 1.039× [0.976, 1.060] | 338,78 → 352,87 | 1.041× [1.004, 1.081] | 1.973,93 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 281,34 → 289,25 | 1.020× [0.993, 1.063] | 279,58 → 293,09 | 1.033× [1.021, 1.082] | 1.025,38 |
| Chiave TEXT presente · frequenza di servizio | op/s | 27.480,42 → 27.575,21 | 1.001× [0.972, 1.032] | 28.246,87 → 28.404,09 | 1.004× [0.998, 1.017] | 111.993,37 |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.443,04 → 5.522,39 | 1.015× [0.983, 1.039] | 5.478,89 → 5.514,01 | 1.017× [0.960, 1.052] | 206.185,57 |
| Intervallo TEXT · frequenza di servizio | op/s | 13.877,26 → 14.365,24 | 1.032× [1.020, 1.035] | 14.085,33 → 14.365,22 | 1.026× [1.018, 1.030] | 54.066,47 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 58,71 → 86,08 | 1.425× [1.330, 1.471] | 58,83 → 75,14 | 1.268× [1.243, 1.363] | 83,88 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 94,03 → 94,13 | 1.012× [0.988, 1.024] | 92,43 → 94,58 | 1.023× [1.006, 1.029] | 101.309,42 |
| UPDATE TEXT · frequenza di servizio | op/s | 36,20 → 44,67 | 1.232× [1.187, 1.239] | 36,10 → 41,87 | 1.160× [1.140, 1.212] | 83,80 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | ms | 2,976 → 2,871 | 0.965× [0.941, 1.027] | 2,945 → 2,831 | 0.960× [0.925, 0.991] | 0,510 |
| Uguaglianza TEXT non indicizzata · P95 | ms | 3,038 → 2,921 | 0.960× [0.938, 1.028] | 2,991 → 2,848 | 0.964× [0.925, 1.038] | 0,523 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 2,930 → 2,844 | 0.965× [0.959, 1.020] | 2,928 → 2,802 | 0.961× [0.920, 0.990] | 0,461 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 3,043 → 2,973 | 0.953× [0.949, 1.006] | 2,998 → 2,903 | 0.963× [0.933, 1.041] | 0,608 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 3,545 → 3,453 | 0.982× [0.940, 1.007] | 3,565 → 3,406 | 0.969× [0.920, 0.974] | 0,970 |
| LIKE TEXT non indicizzato · P95 | ms | 3,618 → 3,517 | 0.972× [0.940, 1.008] | 3,623 → 3,429 | 0.969× [0.936, 1.012] | 0,996 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,533 → 3,409 | 0.978× [0.943, 1.004] | 3,553 → 3,386 | 0.969× [0.928, 0.972] | 0,954 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 3,707 → 3,580 | 0.964× [0.960, 1.021] | 3,732 → 3,551 | 0.957× [0.922, 1.041] | 1,083 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 31,708 → 31,458 | 0.986× [0.985, 0.992] | 31,250 → 31,417 | 1.002× [1.002, 1.015] | 7,354 |
| Chiave TEXT presente · P95 | µs | 37,334 → 38,625 | 1.096× [0.974, 1.193] | 36,458 → 34,833 | 0.958× [0.934, 0.980] | 11,833 |
| Chiave TEXT presente · minimo dei campioni | µs | 27,625 → 27,542 | 0.997× [0.997, 0.998] | 27,292 → 27,583 | 1.011× [0.988, 1.021] | 6,875 |
| Chiave TEXT presente · massimo dei campioni | µs | 122,500 → 124,750 | 1.018× [0.871, 1.212] | 114,750 → 111,125 | 0.968× [0.964, 0.982] | 27,666 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 13,125 → 13,104 | 1.005× [0.984, 1.016] | 12,958 → 13,083 | 1.014× [1.000, 1.015] | 4,584 |
| Chiave TEXT assente · P95 | µs | 15,709 → 15,125 | 0.991× [0.852, 1.008] | 14,917 → 14,166 | 0.944× [0.881, 1.050] | 5,958 |
| Chiave TEXT assente · minimo dei campioni | µs | 12,916 → 12,958 | 1.006× [0.977, 1.020] | 12,667 → 12,875 | 1.016× [1.010, 1.033] | 4,375 |
| Chiave TEXT assente · massimo dei campioni | ms | 3,422 → 3,373 | 0.986× [0.958, 1.019] | 3,402 → 3,377 | 0.980× [0.947, 1.046] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 70,604 → 67,333 | 0.953× [0.952, 0.954] | 70,542 → 67,084 | 0.950× [0.929, 0.976] | 17,604 |
| Intervallo TEXT · P95 | µs | 78,708 → 81,042 | 1.026× [0.995, 1.078] | 78,667 → 80,375 | 1.032× [0.973, 1.050] | 23,083 |
| Intervallo TEXT · minimo dei campioni | µs | 41,375 → 38,208 | 0.910× [0.891, 0.927] | 41,583 → 38,083 | 0.908× [0.898, 0.925] | 12,833 |
| Intervallo TEXT · massimo dei campioni | µs | 105,666 → 100,084 | 0.947× [0.938, 0.956] | 98,083 → 100,542 | 1.025× [0.999, 1.029] | 27,708 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 27,907 → 22,003 | 0.814× [0.788, 0.823] | 26,945 → 23,096 | 0.857× [0.821, 0.888] | 11,988 |
| UPDATE TEXT · P95 | ms | 27,979 → 23,936 | 0.856× [0.823, 0.857] | 27,991 → 24,922 | 0.861× [0.858, 1.096] | 12,021 |
| UPDATE TEXT · minimo dei campioni | ms | 26,838 → 20,869 | 0.812× [0.776, 0.818] | 25,920 → 21,894 | 0.845× [0.835, 0.847] | 11,052 |
| UPDATE TEXT · massimo dei campioni | ms | 27,994 → 24,800 | 0.860× [0.807, 0.889] | 39,636 → 34,990 | 0.883× [0.788, 0.915] | 12,111 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 17,285 → 11,421 | 0.705× [0.659, 0.726] | 16,398 → 12,567 | 0.772× [0.725, 0.797] | 11,977 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 17,397 → 13,358 | 0.768× [0.738, 0.778] | 17,392 → 14,316 | 0.798× [0.790, 1.138] | 12,013 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 16,226 → 10,025 | 0.672× [0.603, 0.707] | 14,826 → 11,191 | 0.748× [0.748, 0.755] | 11,039 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 17,405 → 13,982 | 0.782× [0.707, 0.804] | 28,960 → 24,380 | 0.842× [0.716, 0.891] | 12,104 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,628 → 10,603 | 0.986× [0.976, 1.015] | 10,812 → 10,575 | 0.978× [0.978, 0.989] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,756 → 10,902 | 0.991× [0.986, 1.030] | 11,042 → 10,819 | 0.980× [0.972, 1.000] | 0,017 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,508 → 10,363 | 0.984× [0.975, 0.988] | 10,556 → 10,311 | 0.984× [0.951, 0.985] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,820 → 10,991 | 1.007× [0.987, 1.025] | 11,078 → 10,845 | 0.973× [0.971, 0.997] | 0,021 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,641 → 4,500 | 0.970× [0.970, 0.970] | 9,828 → 6,953 | 0.707× [0.707, 0.707] | 1,926 |
| File principale | MiB | 4,641 → 4,500 | 0.970× [0.970, 0.970] | 9,828 → 6,953 | 0.707× [0.707, 0.707] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,788 → 8,993 | 1.023× [1.023, 1.023] | 4,669 → 6,513 | 1.395× [1.395, 1.395] | 0,284 |
| Potenza media attribuita | W | 0,6862 → 0,7949 | 1.158× [1.125, 1.161] | 0,7001 → 0,7795 | 1.113× [1.090, 1.136] | 0,2129 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 423 → 342 | 0.809× [0.753, 0.813] | 432 → 350 | 0.814× [0.810, 0.843] | 243 |
| CPU di sistema | ms | 68,459 → 67,005 | 0.979× [0.913, 0.984] | 70,695 → 68,296 | 0.966× [0.951, 0.980] | 6,894 |
| CPU totale | ms | 377,514 → 371,346 | 0.971× [0.971, 1.011] | 392,923 → 380,031 | 0.978× [0.958, 0.982] | 54,656 |
| CPU utente | ms | 308,831 → 304,149 | 0.985× [0.968, 1.018] | 321,648 → 311,735 | 0.983× [0.953, 0.986] | 47,965 |
| Occupazione CPU del processo | % | 53,51 → 62,93 | 1.147× [1.122, 1.187] | 55,01 → 60,86 | 1.095× [1.092, 1.137] | 18,91 |
| RSS corrente a fine telemetria | MiB | 18,234 → 17,922 | 0.981× [0.979, 0.991] | 18,344 → 18,047 | 0.984× [0.976, 0.989] | 12,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 40,781 → 40,469 | 0.992× [0.992, 0.992] | 45,883 → 45,285 | 0.987× [0.987, 0.987] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 57,809 → 67,336 | 1.165× [1.147, 1.172] | 64,668 → 72,759 | 1.125× [1.100, 1.148] | 1,900 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 484,065 → 477,235 | 0.981× [0.973, 0.989] | 496,753 → 485,168 | 0.977× [0.977, 0.978] | 61,527 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 222 → 216 | 0.991× [0.968, 1.018] | 221 → 223 | 1.032× [0.951, 1.045] | 213 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,234 → 17,922 | 0.981× [0.979, 0.991] | 18,344 → 18,047 | 0.984× [0.976, 0.989] | 12,688 |
| Intervallo wall della telemetria | ms | 705,450 → 601,000 | 0.851× [0.847, 0.865] | 709,515 → 622,402 | 0.877× [0.860, 0.897] | 287,898 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 105,777 → 101,844 | 0.963× [0.963, 0.963] | 102,675 → 102,747 | 1.001× [1.001, 1.001] | 81,465 |
| Consolidamento | ms | 0 → 0 | — | 149,888 → 13,382 | 0.089× [0.089, 0.089] | 0 |
| Caricamento SQL | ms | 29,798 → 28,763 | 0.965× [0.965, 0.965] | 28,845 → 28,766 | 0.997× [0.997, 0.997] | 106,185 |
| Durata totale del caricamento | ms | 158,276 → 150,730 | 0.952× [0.952, 0.952] | 300,241 → 165,328 | 0.551× [0.551, 0.551] | 197,660 |
| Lettura del payload logico | GiB/s | 2,118 → 2,148 | 1.014× [1.014, 1.014] | 2,238 → 2,176 | 0.972× [0.972, 0.972] | 2,371 |
| Lettura logica con aperture e verifica | GiB/s | 1,654 → 1,708 | 1.032× [1.032, 1.032] | 1,728 → 1,750 | 1.013× [1.013, 1.013] | 1,835 |
| Scansione e materializzazione | ms | 14,752 → 14,550 | 0.986× [0.986, 0.986] | 13,961 → 14,360 | 1.029× [1.029, 1.029] | 13,178 |
| Aperture durante scansione | µs | 322,209 → 310,541 | 0.964× [0.964, 0.964] | 300,333 → 607,875 | 2.024× [2.024, 2.024] | 614,625 |
| Durata totale della scansione | ms | 18,893 → 18,299 | 0.969× [0.969, 0.969] | 18,085 → 17,860 | 0.988× [0.988, 0.988] | 17,026 |
| Preparazione | ms | 22,614 → 20,010 | 0.885× [0.885, 0.885] | 18,759 → 20,379 | 1.086× [1.086, 1.086] | 9,529 |
| Verifica dei risultati | ms | 3,724 → 3,337 | 0.896× [0.896, 0.896] | 3,737 → 2,814 | 0.753× [0.753, 0.753] | 2,784 |
| Durata totale del carico | ms | 177,170 → 169,030 | 0.954× [0.954, 0.954] | 318,326 → 183,188 | 0.575× [0.575, 0.575] | 214,687 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 80,312 → 40,266 | 0.501× [0.501, 0.501] | 32,133 |
| File principale | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 80,312 → 40,266 | 0.501× [0.501, 0.501] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,793 → 3,792 | 1.000× [1.000, 1.000] | 3,796 → 3,791 | 0.999× [0.999, 0.999] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,767 → 4,766 | 1.000× [1.000, 1.000] | 9,527 → 4,771 | 0.501× [0.501, 0.501] | 2,035 |
| Potenza media attribuita | W | 0,5097 → 0,5336 | 1.047× [1.047, 1.047] | 0,5606 → 0,5149 | 0.918× [0.918, 0.918] | 1,0957 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 82 → 84 | 1.024× [1.024, 1.024] | 243 → 60 | 0.247× [0.247, 0.247] | 32 |
| CPU totale per riga logica del carico | ns/riga | 509.808,59 → 504.191,41 | 0.989× [0.989, 0.989] | 959.796,88 → 493.980,47 | 0.515× [0.515, 0.515] | 747.917,97 |
| CPU di sistema | ms | 85,365 → 83,968 | 0.984× [0.984, 0.984] | 162,790 → 81,504 | 0.501× [0.501, 0.501] | 167,706 |
| CPU totale | ms | 130,511 → 129,073 | 0.989× [0.989, 0.989] | 245,708 → 126,459 | 0.515× [0.515, 0.515] | 191,467 |
| CPU utente | ms | 45,146 → 45,105 | 0.999× [0.999, 0.999] | 82,918 → 44,955 | 0.542× [0.542, 0.542] | 23,761 |
| Occupazione CPU del processo | % | 73,66 → 76,36 | 1.037× [1.037, 1.037] | 77,19 → 69,03 | 0.894× [0.894, 0.894] | 89,18 |
| RSS corrente a fine telemetria | MiB | 55,422 → 55,438 | 1.000× [1.000, 1.000] | 55,641 → 55,484 | 0.997× [0.997, 0.997] | 45,234 |
| Byte letti attribuiti dal sistema | MiB | 1,484 → 1,656 | 1.116× [1.116, 1.116] | 0,012 → 0 | 0.000× [0.000, 0.000] | 0,047 |
| Velocità di lettura attribuita | MiB/s | 8,378 → 9,799 | 1.170× [1.170, 1.170] | 0,037 → 0 | 0.000× [0.000, 0.000] | 0,218 |
| Byte scritti attribuiti dal sistema | MiB | 152,547 → 152,516 | 1.000× [1.000, 1.000] | 304,871 → 152,660 | 0.501× [0.501, 0.501] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 861,021 → 902,301 | 1.048× [1.048, 1.048] | 957,732 → 833,352 | 0.870× [0.870, 0.870] | 303,386 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,890 → 2,886 | 0.999× [0.999, 0.999] | 5,711 → 3,018 | 0.529× [0.529, 0.529] | 7,528 |
| Energia attribuita | mJ | 90,301 → 90,193 | 0.999× [0.999, 0.999] | 178,460 → 94,323 | 0.529× [0.529, 0.529] | 235,237 |
| Energia attribuita per riga logica del carico | nJ/riga | 352.739,75 → 352.317,63 | 0.999× [0.999, 0.999] | 697.110,20 → 368.450,95 | 0.529× [0.529, 0.529] | 918.894,23 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.203 → 3.203 | 1.000× [1.000, 1.000] | 3.217 → 3.206 | 0.997× [0.997, 0.997] | 2.561 |
| Page-in | unità | 84 → 88 | 1.048× [1.048, 1.048] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 55,422 → 55,438 | 1.000× [1.000, 1.000] | 55,641 → 55,484 | 0.997× [0.997, 0.997] | 45,250 |
| Intervallo wall della telemetria | ms | 177,170 → 169,030 | 0.954× [0.954, 0.954] | 318,326 → 183,188 | 0.575× [0.575, 0.575] | 214,687 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,338 → 3,300 | 0.988× [0.988, 0.988] | 6,332 → 6,137 | 0.969× [0.969, 0.969] | 3,710 |
| Consolidamento | s | 0 → 0 | — | 8,013 → 0,661 | 0.082× [0.082, 0.082] | 0 |
| Caricamento SQL | s | 0,909 → 0,909 | 0.999× [0.999, 0.999] | 0,901 → 0,899 | 0.998× [0.998, 0.998] | 3,314 |
| Durata totale del caricamento | s | 4,992 → 4,826 | 0.967× [0.967, 0.967] | 16,333 → 8,411 | 0.515× [0.515, 0.515] | 7,353 |
| Lettura del payload logico | GiB/s | 2,871 → 2,892 | 1.007× [1.007, 1.007] | 2,994 → 3,143 | 1.050× [1.050, 1.050] | 3,217 |
| Lettura logica con aperture e verifica | GiB/s | 2,242 → 2,254 | 1.005× [1.005, 1.005] | 2,329 → 2,432 | 1.044× [1.044, 1.044] | 2,368 |
| Scansione e materializzazione | ms | 348,259 → 345,749 | 0.993× [0.993, 0.993] | 333,951 → 318,168 | 0.953× [0.953, 0.953] | 310,845 |
| Aperture durante scansione | ms | 9,472 → 9,383 | 0.991× [0.991, 0.991] | 9,251 → 8,792 | 0.950× [0.950, 0.950] | 15,694 |
| Durata totale della scansione | ms | 445,957 → 443,617 | 0.995× [0.995, 0.995] | 429,438 → 411,249 | 0.958× [0.958, 0.958] | 422,382 |
| Preparazione | s | 0,742 → 0,616 | 0.830× [0.830, 0.830] | 1,086 → 0,713 | 0.656× [0.656, 0.656] | 0,311 |
| Verifica dei risultati | ms | 85,605 → 85,864 | 1.003× [1.003, 1.003] | 83,877 → 82,022 | 0.978× [0.978, 0.978] | 83,103 |
| Durata totale del carico | s | 5,438 → 5,270 | 0.969× [0.969, 0.969] | 16,763 → 8,823 | 0.526× [0.526, 0.526] | 7,775 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 1,258 | 0.501× [0.501, 0.501] | 1,004 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 1,258 | 0.501× [0.501, 0.501] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,793 → 3,780 | 0.997× [0.997, 0.997] | 3,796 → 3,791 | 0.999× [0.999, 0.999] | 2,025 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,767 → 4,751 | 0.997× [0.997, 0.997] | 9,527 → 4,771 | 0.501× [0.501, 0.501] | 2,033 |
| Potenza media attribuita | W | 0,5374 → 0,5547 | 1.032× [1.032, 1.032] | 0,3371 → 0,3265 | 0.969× [0.969, 0.969] | 0,9289 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.774 → 1.469 | 0.828× [0.828, 0.828] | 8.977 → 1.876 | 0.209× [0.209, 0.209] | 1.025 |
| CPU totale per riga logica del carico | ns/riga | 471.858,40 → 471.472,78 | 0.999× [0.999, 0.999] | 918.238,89 → 447.067,75 | 0.487× [0.487, 0.487] | 705.583,98 |
| CPU di sistema | s | 2,464 → 2,459 | 0.998× [0.998, 0.998] | 4,911 → 2,268 | 0.462× [0.462, 0.462] | 5,040 |
| CPU totale | s | 3,865 → 3,862 | 0.999× [0.999, 0.999] | 7,522 → 3,662 | 0.487× [0.487, 0.487] | 5,780 |
| CPU utente | s | 1,401 → 1,403 | 1.002× [1.002, 1.002] | 2,611 → 1,395 | 0.534× [0.534, 0.534] | 0,740 |
| Occupazione CPU del processo | % | 71,09 → 73,29 | 1.031× [1.031, 1.031] | 44,87 → 41,51 | 0.925× [0.925, 0.925] | 74,34 |
| RSS corrente a fine telemetria | MiB | 56,531 → 56,781 | 1.004× [1.004, 1.004] | 56,219 → 56,641 | 1.008× [1.008, 1.008] | 46,516 |
| Byte letti attribuiti dal sistema | MiB | 0,250 → 0,004 | 0.016× [0.016, 0.016] | 13,059 → 0 | 0.000× [0.000, 0.000] | 0,148 |
| Velocità di lettura attribuita | KiB/s | 47,078 → 0,759 | 0.016× [0.016, 0.016] | 797,723 → 0 | 0.000× [0.000, 0.000] | 19,550 |
| Byte scritti attribuiti dal sistema | GiB | 4,767 → 4,751 | 0.997× [0.997, 0.997] | 9,527 → 4,771 | 0.501× [0.501, 0.501] | 2,033 |
| Velocità di scrittura attribuita | MiB/s | 897,699 → 923,128 | 1.028× [1.028, 1.028] | 581,998 → 553,707 | 0.951× [0.951, 0.951] | 267,792 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,922 → 2,923 | 1.000× [1.000, 1.000] | 5,651 → 2,881 | 0.510× [0.510, 0.510] | 7,222 |
| Energia attribuita | J | 2,922 → 2,923 | 1.000× [1.000, 1.000] | 5,651 → 2,881 | 0.510× [0.510, 0.510] | 7,222 |
| Energia attribuita per riga logica del carico | nJ/riga | 356.689,71 → 356.866,16 | 1.000× [1.000, 1.000] | 689.778,30 → 351.665,38 | 0.510× [0.510, 0.510] | 881.592,76 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.274 → 3.289 | 1.005× [1.005, 1.005] | 3.254 → 3.280 | 1.008× [1.008, 1.008] | 2.924 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 2 | 2.000× [2.000, 2.000] | 8 |
| Picco RSS del processo a fine telemetria | MiB | 56,531 → 56,781 | 1.004× [1.004, 1.004] | 56,219 → 56,641 | 1.008× [1.008, 1.008] | 46,531 |
| Intervallo wall della telemetria | s | 5,438 → 5,270 | 0.969× [0.969, 0.969] | 16,763 → 8,823 | 0.526× [0.526, 0.526] | 7,775 |
