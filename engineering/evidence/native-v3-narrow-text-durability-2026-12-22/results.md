# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`. Manifesto candidato `51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

I risultati originali appartengono al commit pubblicato `07b0ef413875d81167f2eb060b1f56134d8b42a4` e coincidono con la revisione sorgente locale `d31846e04f5f00fac4b13ddeea11de848f3f4338`. Il [record della campagna](README.md) riporta i comandi `git show` per recuperare gli oggetti originali.

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 295.148,71 → 296.781,10 | 1.003× [1.002, 1.009] | 246.817,61 → 237.738,70 | 0.963× [0.932, 0.992] | 361.858,75 |
| Lettura completata · P50 | µs | 32,250 → 32 | 0.995× [0.972, 1.008] | 38,583 → 38,729 | 1.004× [0.968, 1.019] | 14,667 |
| Lettura completata · P99 | µs | 129,750 → 142,667 | 1.196× [0.932, 1.343] | 164,208 → 187,125 | 1.140× [0.968, 1.289] | 89,208 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 664,94 → 656,40 | 0.987× [0.967, 1.008] | 673,33 → 649,83 | 0.970× [0.961, 0.984] | 614,73 |
| Picco RSS del processo a fine telemetria | MiB | 10,484 → 10,453 | 0.996× [0.994, 0.999] | 12,531 → 12,469 | 0.996× [0.986, 0.999] | 8,328 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 63,40 → 65,35 | 1.031× [0.971, 1.055] | 63,69 → 62,57 | 0.965× [0.954, 1.030] | 250,72 |
| Operazioni completate, checkpoint finale incluso | op/s | 507,22 → 522,79 | 1.031× [0.971, 1.055] | 509,50 → 500,53 | 0.965× [0.954, 1.030] | 2.005,74 |
| Letture completate | op/s | 443,82 → 457,44 | 1.031× [0.971, 1.055] | 445,81 → 437,96 | 0.965× [0.954, 1.030] | 1.796,93 |
| Scrittura completata · P95 | ms | 16,854 → 17,096 | 1.041× [1.006, 1.247] | 19,003 → 17,020 | 0.896× [0.705, 1.231] | 4,041 |
| Lettura completata · P99 | µs | 523,959 → 596,500 | 1.020× [0.729, 1.220] | 669,541 → 649,375 | 0.970× [0.930, 0.984] | 119,292 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 8,33 → 8,37 | 0.960× [0.897, 1.177] | 7,93 → 8,22 | 1.010× [0.944, 1.037] | 7,62 |
| Picco RSS del processo a fine telemetria | MiB | 10,656 → 10,516 | 0.987× [0.982, 1.009] | 12,391 → 12,375 | 0.997× [0.991, 1.000] | 7,859 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 346.556,9 → 348.680,1 | 1.006× [0.988, 1.017] | 345.111,5 → 350.878,6 | 1.018× [1.008, 1.023] | 306.817,3 |
| Commit e checkpoint | ms | 651,212 → 603,991 | 0.928× [0.889, 0.928] | 673,973 → 611,823 | 0.890× [0.889, 0.951] | 122,812 |
| Righe durevoli | righe/s | 282.746,2 → 287.984,0 | 1.019× [1.003, 1.035] | 278.906,8 → 288.818,7 | 1.037× [1.016, 1.040] | 295.802,6 |
| Righe, tutte le fasi previste | righe/s | 282.746,2 → 287.984,0 | 1.019× [1.003, 1.035] | 200.186,6 → 203.856,6 | 1.020× [0.977, 1.026] | 295.802,6 |
| File principale | MiB | 193,188 → 143,344 | 0.742× [0.742, 0.742] | 323,125 → 273,281 | 0.846× [0.846, 0.846] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,775 → 3,121 | 0.827× [0.827, 0.845] | 6,718 → 6,063 | 0.903× [0.894, 0.903] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,203 → 15,031 | 0.986× [0.983, 0.990] | 11,891 |
| Riapertura | ms | 6,020 → 0,349 | 0.061× [0.058, 0.071] | 3,892 → 0,401 | 0.103× [0.079, 0.140] | 0,998 |
| SUM filtrata · prima chiamata | ms | 96,127 → 84,158 | 0.874× [0.872, 0.893] | 75,535 → 71,834 | 0.951× [0.941, 0.974] | 59,915 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 189,292 → 170,292 | 0.917× [0.900, 0.934] | 346,417 → 357,333 | 1.011× [0.943, 1.061] | 177,625 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,666 | 1.056× [1.016, 1.280] | 2,500 → 2,167 | 0.867× [0.295, 1.019] | 22,250 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 11,076 → 11,038 | 0.999× [0.987, 1.138] | 11,785 → 13,119 | 1.114× [0.988, 1.128] | 11,026 |
| Ordinamento non indicizzato · P50 | ms | 23,315 → 23,312 | 0.997× [0.983, 1.025] | 24,864 → 25,075 | 1.012× [0.995, 1.023] | 33,778 |
| JOIN e aggregazione · P50 | ms | 29,599 → 29,407 | 0.982× [0.917, 1.029] | 30,427 → 30,998 | 1.021× [1.019, 1.027] | 23,481 |
| JOIN di tre tabelle · P50 | µs | 135,625 → 137,875 | 1.040× [0.924, 1.144] | 196,084 → 208,167 | 1.092× [1.052, 1.115] | 43,125 |
| Funzione finestra di rango · P50 | µs | 95,625 → 96,083 | 1.031× [0.997, 1.056] | 124,042 → 127,667 | 1.029× [1.021, 1.039] | 137,250 |
| Picco RSS del processo a fine telemetria | MiB | 36,859 → 36,891 | 1.000× [1.000, 1.301] | 28,781 → 37,312 | 1.296× [1.003, 1.299] | 26,578 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 5,179 → 5,183 | 1.001× [1.001, 1.001] | 14,605 → 16,287 | 1.115× [1.115, 1.115] | 6,776 |
| Durata totale della scansione | s | 1,250 → 0,451 | 0.361× [0.361, 0.361] | 3,333 → 1,368 | 0.410× [0.410, 0.410] | 0,450 |
| Lettura logica con aperture e verifica | GiB/s | 0,800 → 2,217 | 2.772× [2.772, 2.772] | 0,300 → 0,731 | 2.437× [2.437, 2.437] | 2,220 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 4,767 | 0.827× [0.827, 0.827] | 10,517 → 9,527 | 0.906× [0.906, 0.906] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 54,250 → 56,281 | 1.037× [1.037, 1.037] | 55,203 → 56,391 | 1.022× [1.022, 1.022] | 45,672 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,458 → 2,927 | 0.846× [0.846, 0.846] | 6,388 → 5,698 | 0.892× [0.892, 0.892] | 7,160 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 12,167 |
| Operazioni completate (totale) | op/s | 72.515,27 → 71.913,47 | 0.988× [0.981, 0.996] | 53.230,75 → 53.574,23 | 0.999× [0.982, 1.008] | 250.540,47 |
| Letture completate | op/s | 72.515,27 → 71.913,47 | 0.988× [0.981, 0.996] | 53.230,75 → 53.574,23 | 0.999× [0.982, 1.008] | 250.540,47 |
| Lettura completata · frequenza di servizio | op/s | 73.676,91 → 73.088,94 | 0.986× [0.981, 0.995] | 53.885,65 → 54.223,81 | 0.998× [0.984, 1.007] | 263.544,22 |
| Preparazione | ms | 32,152 → 32,156 | 1.003× [0.959, 1.024] | 56,523 → 55,370 | 0.980× [0.898, 0.990] | 18,324 |
| Durata totale del carico | ms | 3,530 → 3,560 | 1.012× [1.004, 1.019] | 4,809 → 4,778 | 1.001× [0.992, 1.019] | 1,022 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 20,729 → 20,583 | 0.993× [0.924, 1.045] | 24,625 → 24,792 | 1.008× [1.005, 1.015] | 3,666 |
| Lettura completata · P95 | µs | 26,667 → 27,417 | 1.031× [1.028, 1.035] | 36,209 → 36,416 | 1.008× [1.006, 1.026] | 4,125 |
| Lettura completata · P99 | µs | 37,542 → 37,708 | 1.004× [0.770, 1.429] | 51,333 → 52,166 | 1.012× [0.988, 1.045] | 6,584 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,875 | 0.955× [0.952, 1.000] | 0,916 → 0,875 | 0.955× [0.952, 0.955] | 3,459 |
| Lettura completata · massimo dei campioni | µs | 47,084 → 48,208 | 0.981× [0.974, 1.117] | 74,292 → 76,833 | 1.064× [0.988, 1.128] | 21,584 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,250 → 9,297 | 1.008× [1.000, 1.008] | 10,344 → 10,375 | 1.003× [1.002, 1.005] | 6,922 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,3111 → 1,3050 | 0.995× [0.989, 0.999] | 1,2399 → 1,2641 | 1.020× [1.003, 1.024] | 1,3768 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 1 | 1.000× [0.500, 1.000] | 2 → 2 | 1.000× [0.500, 1.000] | 1 |
| CPU di sistema | µs | 552 → 553 | 1.002× [0.991, 1.030] | 460 → 480 | 1.033× [1.019, 1.138] | 323 |
| CPU totale | ms | 3,560 → 3,595 | 1.014× [1.006, 1.020] | 4,834 → 4,818 | 1.001× [0.993, 1.022] | 1,051 |
| CPU utente | ms | 2,990 → 3,040 | 1.017× [1.009, 1.018] | 4,363 → 4,331 | 0.999× [0.989, 1.011] | 0,727 |
| Occupazione CPU del processo | % | 100,88 → 101,00 | 1.002× [1.001, 1.002] | 100,50 → 100,70 | 1.001× [1.000, 1.004] | 102,86 |
| RSS corrente a fine telemetria | MiB | 9,156 → 9,203 | 1.009× [1.000, 1.009] | 10,250 → 10,281 | 1.003× [1.002, 1.005] | 6,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,628 → 4,656 | 1.001× [1.000, 1.018] | 5,858 → 6,032 | 1.025× [0.995, 1.039] | 1,437 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 15 → 16 | 1.067× [0.941, 1.214] | 19 → 20 | 1.000× [1.000, 1.278] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,250 → 9,297 | 1.008× [1.000, 1.008] | 10,344 → 10,375 | 1.003× [1.002, 1.005] | 6,922 |
| Intervallo wall della telemetria | ms | 3,530 → 3,560 | 1.012× [1.004, 1.019] | 4,809 → 4,778 | 1.001× [0.992, 1.019] | 1,022 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,458 |
| Operazioni completate (totale) | op/s | 132.107,72 → 132.475,18 | 1.004× [1.000, 1.018] | 101.908,29 → 102.748,48 | 0.985× [0.963, 1.014] | 295.356,22 |
| Letture completate | op/s | 132.107,72 → 132.475,18 | 1.004× [1.000, 1.018] | 101.908,29 → 102.748,48 | 0.985× [0.963, 1.014] | 295.356,22 |
| Lettura completata · frequenza di servizio | op/s | 67.315,32 → 67.767,73 | 0.997× [0.991, 1.007] | 51.798,74 → 52.170,37 | 0.980× [0.944, 1.013] | 155.139,95 |
| Preparazione | ms | 30,215 → 29,987 | 0.972× [0.901, 1.017] | 53,807 → 51,284 | 0.947× [0.828, 0.996] | 20,785 |
| Durata totale del carico | ms | 3,876 → 3,865 | 0.996× [0.983, 1.000] | 5,024 → 4,983 | 1.016× [0.986, 1.038] | 1,734 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 25,042 → 25,833 | 1.023× [0.966, 1.062] | 33,958 → 34,604 | 1.022× [1.006, 1.029] | 4,333 |
| Lettura completata · P95 | µs | 28,500 → 28,416 | 0.996× [0.994, 1.012] | 36,750 → 37,500 | 1.032× [0.999, 1.074] | 13,125 |
| Lettura completata · P99 | µs | 38,209 → 35,291 | 0.924× [0.869, 0.965] | 73,500 → 51,458 | 0.977× [0.700, 1.366] | 15,833 |
| Lettura completata · minimo dei campioni | µs | 0,875 → 0,833 | 0.954× [0.952, 1.000] | 0,917 → 0,875 | 1.000× [0.913, 1.000] | 2,292 |
| Lettura completata · massimo dei campioni | µs | 90,417 → 89,708 | 0.992× [0.977, 1.008] | 120,333 → 116,834 | 0.971× [0.971, 1.840] | 31,500 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,375 → 9,453 | 1.008× [1.005, 1.008] | 10,688 → 10,656 | 0.996× [0.990, 1.001] | 7,109 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2246 → 2,4262 | 1.981× [1.003, 2.048] | 2,4096 → 2,4362 | 1.018× [1.006, 1.027] | 1,9454 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7 → 5 | 0.833× [0.571, 1.100] | 4 → 3 | 0.750× [0.250, 1.357] | 138 |
| CPU di sistema | ms | 1,452 → 1,421 | 0.976× [0.958, 0.979] | 1,128 → 1,090 | 1.005× [0.958, 1.018] | 1,254 |
| CPU totale | ms | 7,691 → 7,676 | 1.002× [0.995, 1.008] | 10,004 → 9,949 | 1.014× [0.988, 1.024] | 3,168 |
| CPU utente | ms | 6,239 → 6,236 | 1.008× [0.999, 1.019] | 8,876 → 8,859 | 1.016× [0.992, 1.025] | 1,886 |
| Occupazione CPU del processo | % | 194,37 → 198,61 | 1.006× [0.995, 1.025] | 197,97 → 199,51 | 1.002× [0.977, 1.009] | 182,75 |
| RSS corrente a fine telemetria | MiB | 9,172 → 9,250 | 1.008× [1.005, 1.009] | 10,484 → 10,453 | 0.996× [0.990, 1.001] | 7,062 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,732 → 9,377 | 1.982× [1.000, 2.012] | 11,880 → 12,140 | 1.022× [1.004, 1.066] | 3,277 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 23 → 25 | 1.042× [1.000, 1.130] | 36 → 37 | 1.000× [0.902, 1.028] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,375 → 9,453 | 1.008× [1.005, 1.008] | 10,688 → 10,656 | 0.996× [0.990, 1.001] | 7,109 |
| Intervallo wall della telemetria | ms | 3,876 → 3,865 | 0.996× [0.983, 1.000] | 5,024 → 4,983 | 1.016× [0.986, 1.038] | 1,734 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 25,584 |
| Operazioni completate (totale) | op/s | 176.569,50 → 180.410,07 | 1.063× [1.022, 1.087] | 147.316,06 → 142.969,34 | 1.046× [0.912, 1.064] | 296.021,52 |
| Letture completate | op/s | 176.569,50 → 180.410,07 | 1.063× [1.022, 1.087] | 147.316,06 → 142.969,34 | 1.046× [0.912, 1.064] | 296.021,52 |
| Lettura completata · frequenza di servizio | op/s | 50.230,82 → 47.894,89 | 0.978× [0.953, 1.065] | 39.040,16 → 39.816,68 | 1.033× [0.912, 1.033] | 83.821,80 |
| Preparazione | ms | 30,715 → 31,335 | 0.964× [0.861, 1.045] | 53,507 → 55,410 | 1.036× [0.994, 1.043] | 22,266 |
| Durata totale del carico | ms | 5,799 → 5,676 | 0.940× [0.920, 0.979] | 6,951 → 7,162 | 0.956× [0.939, 1.096] | 3,459 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 25,458 → 28,104 | 1.078× [1.049, 1.117] | 36,396 → 35,396 | 0.978× [0.973, 1.021] | 5,688 |
| Lettura completata · P95 | µs | 45,583 → 42,959 | 0.942× [0.742, 1.031] | 57,917 → 56,750 | 0.954× [0.952, 1.110] | 39,167 |
| Lettura completata · P99 | µs | 93,875 → 94,084 | 1.002× [0.701, 1.045] | 114,833 → 110,250 | 1.010× [0.800, 1.538] | 72,750 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [1.000, 1.045] | 0,917 → 0,916 | 1.000× [0.955, 1.091] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 228,958 → 209,166 | 1.047× [0.563, 1.588] | 338,833 → 440,250 | 1.536× [0.484, 1.719] | 107,584 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,812 → 9,797 | 0.997× [0.995, 0.998] | 11,266 → 11,344 | 1.000× [0.957, 1.144] | 7,516 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,2108 → 3,1495 | 1.065× [0.981, 1.180] | 3,0272 → 3,3017 | 1.157× [0.916, 1.172] | 1,5750 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 136 → 118 | 0.978× [0.868, 1.420] | 86 → 117 | 1.360× [0.762, 1.892] | 575 |
| CPU di sistema | ms | 5,082 → 4,899 | 1.007× [0.944, 1.043] | 4,036 → 4,020 | 1.007× [0.970, 1.108] | 4,565 |
| CPU totale | ms | 19,597 → 19,636 | 1.025× [0.987, 1.027] | 24,664 → 24,414 | 1.007× [0.989, 1.035] | 9,063 |
| CPU utente | ms | 14,515 → 14,737 | 1.019× [1.002, 1.034] | 20,606 → 20,491 | 1.007× [0.993, 1.022] | 5,035 |
| Occupazione CPU del processo | % | 335,01 → 354,53 | 1.073× [1.049, 1.090] | 354,82 → 341,55 | 1.035× [0.944, 1.072] | 282,17 |
| RSS corrente a fine telemetria | MiB | 9,391 → 9,375 | 0.997× [0.995, 0.998] | 10,844 → 10,922 | 1.000× [0.955, 1.150] | 7,453 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 18,621 → 17,876 | 1.001× [0.960, 1.086] | 21,042 → 23,280 | 1.101× [1.004, 1.106] | 5,851 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 45 → 42 | 0.911× [0.894, 1.070] | 74 → 73 | 0.959× [0.938, 1.000] | 20 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,812 → 9,797 | 0.997× [0.995, 0.998] | 11,266 → 11,344 | 1.000× [0.957, 1.144] | 7,516 |
| Intervallo wall della telemetria | ms | 5,799 → 5,676 | 0.940× [0.920, 0.979] | 6,951 → 7,162 | 0.956× [0.939, 1.096] | 3,459 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,916 |
| Operazioni completate (totale) | op/s | 295.148,71 → 296.781,10 | 1.003× [1.002, 1.009] | 246.817,61 → 237.738,70 | 0.963× [0.932, 0.992] | 361.858,75 |
| Letture completate | op/s | 295.148,71 → 296.781,10 | 1.003× [1.002, 1.009] | 246.817,61 → 237.738,70 | 0.963× [0.932, 0.992] | 361.858,75 |
| Lettura completata · frequenza di servizio | op/s | 39.388,65 → 39.823,96 | 1.005× [0.994, 1.027] | 33.741,84 → 32.802,55 | 0.972× [0.969, 0.976] | 47.927,60 |
| Preparazione | ms | 30,617 → 29,236 | 0.964× [0.929, 0.993] | 52,432 → 52,083 | 0.989× [0.963, 1.067] | 18,864 |
| Durata totale del carico | ms | 6,939 → 6,901 | 0.997× [0.991, 0.998] | 8,298 → 8,614 | 1.038× [1.008, 1.073] | 5,660 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 32,250 → 32 | 0.995× [0.972, 1.008] | 38,583 → 38,729 | 1.004× [0.968, 1.019] | 14,667 |
| Lettura completata · P95 | µs | 62,667 → 55,291 | 0.934× [0.845, 0.957] | 67,125 → 71,084 | 1.048× [1.012, 1.059] | 60,750 |
| Lettura completata · P99 | µs | 129,750 → 142,667 | 1.196× [0.932, 1.343] | 164,208 → 187,125 | 1.140× [0.968, 1.289] | 89,208 |
| Lettura completata · minimo dei campioni | µs | 0,959 → 0,875 | 0.917× [0.912, 0.954] | 1,083 → 0,958 | 0.885× [0.785, 1.000] | 2,292 |
| Lettura completata · massimo dei campioni | µs | 323,875 → 359,209 | 1.122× [1.109, 1.375] | 358 → 459,958 | 1.579× [1.159, 1.588] | 124,459 |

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
| Spazio allocato dal filesystem | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,062 → 1,062 | 1.000× [1.000, 1.000] | 2,266 → 2,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,484 → 10,453 | 0.996× [0.994, 0.999] | 12,531 → 12,469 | 0.996× [0.986, 0.999] | 8,328 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 5,3521 → 5,3783 | 1.005× [1.001, 1.006] | 5,3992 → 5,3042 | 0.990× [0.951, 1.075] | 3,4088 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 591 → 561 | 0.949× [0.837, 0.975] | 409 → 443 | 1.055× [1.042, 1.086] | 1.722 |
| CPU di sistema | ms | 13,648 → 13,399 | 0.982× [0.930, 1.005] | 10,975 → 11,340 | 1.030× [1.000, 1.110] | 22,402 |
| CPU totale | ms | 46,014 → 45,134 | 0.978× [0.966, 1.005] | 55,814 → 55,730 | 0.997× [0.992, 1.040] | 34,653 |
| CPU utente | ms | 32,349 → 31,735 | 0.981× [0.976, 1.005] | 44,839 → 44,390 | 0.990× [0.989, 1.023] | 12,446 |
| Occupazione CPU del processo | % | 664,94 → 656,40 | 0.987× [0.967, 1.008] | 673,33 → 649,83 | 0.970× [0.961, 0.984] | 614,73 |
| RSS corrente a fine telemetria | MiB | 9,625 → 9,594 | 0.995× [0.994, 1.000] | 11,672 → 11,609 | 0.996× [0.985, 0.999] | 8,156 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 37,120 → 36,981 | 0.999× [0.996, 1.003] | 44,790 → 45,502 | 1.020× [0.997, 1.116] | 19,328 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 84 | 0.976× [0.966, 1.036] | 150 → 143 | 0.953× [0.887, 1.034] | 47 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,484 → 10,453 | 0.996× [0.994, 0.999] | 12,531 → 12,469 | 0.996× [0.986, 0.999] | 8,328 |
| Intervallo wall della telemetria | ms | 6,939 → 6,901 | 0.997× [0.991, 0.998] | 8,298 → 8,614 | 1.038× [1.008, 1.073] | 5,660 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,035 |
| Operazioni completate (totale) | op/s | 125,88 → 123,19 | 0.971× [0.950, 1.001] | 123,87 → 129,53 | 1.053× [0.993, 1.066] | 502,43 |
| Operazioni completate, checkpoint finale incluso | op/s | 125,88 → 123,19 | 0.971× [0.950, 1.001] | 123,87 → 129,53 | 1.053× [0.993, 1.066] | 479,01 |
| Scritture completate, checkpoint finale incluso | op/s | 62,94 → 61,60 | 0.971× [0.950, 1.001] | 61,93 → 64,76 | 1.053× [0.993, 1.066] | 239,50 |
| Letture completate | op/s | 62,94 → 61,60 | 0.971× [0.950, 1.001] | 61,93 → 64,76 | 1.053× [0.993, 1.066] | 251,21 |
| Lettura completata · frequenza di servizio | op/s | 31.789,33 → 31.203,07 | 0.903× [0.694, 1.022] | 29.969,59 → 28.837,56 | 0.962× [0.852, 0.983] | 154.526,67 |
| Preparazione | ms | 33,211 → 32,725 | 1.012× [0.925, 1.117] | 57,721 → 60,615 | 1.061× [1.015, 1.105] | 21,171 |
| Durata totale del carico | ms | 508,414 → 519,510 | 1.030× [0.999, 1.053] | 516,691 → 494,094 | 0.949× [0.938, 1.007] | 127,381 |
| Scritture completate | op/s | 62,94 → 61,60 | 0.971× [0.950, 1.001] | 61,93 → 64,76 | 1.053× [0.993, 1.066] | 251,21 |
| Scrittura completata · frequenza di servizio | op/s | 62,95 → 61,61 | 0.971× [0.950, 1.001] | 61,94 → 64,77 | 1.053× [0.993, 1.066] | 251,34 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 28,083 → 35,729 | 1.248× [1.027, 1.415] | 39,521 → 40,375 | 1.019× [1.014, 1.694] | 5,208 |
| Lettura completata · P95 | µs | 97,416 → 66,167 | 0.716× [0.463, 1.450] | 84,875 → 90,584 | 1.105× [0.977, 1.272] | 11,167 |
| Lettura completata · minimo dei campioni | µs | 1,333 → 1,292 | 0.969× [0.937, 1.399] | 1,166 → 1,250 | 1.036× [1.000, 1.250] | 4,333 |
| Lettura completata · massimo dei campioni | µs | 277,125 → 348,167 | 1.420× [1.171, 1.447] | 305 → 321,292 | 1.045× [0.944, 1.066] | 30,666 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,862 → 16,015 | 1.059× [1.003, 1.066] | 16,002 → 15,334 | 0.940× [0.908, 1.000] | 3,982 |
| Scrittura completata · P95 | ms | 18,970 → 17,917 | 0.900× [0.780, 1.149] | 17,206 → 17,755 | 1.032× [0.805, 1.292] | 4,431 |
| Scrittura completata · minimo dei campioni | ms | 13,602 → 14,974 | 1.068× [0.871, 1.212] | 14,987 → 13,028 | 0.931× [0.810, 0.932] | 2,807 |
| Scrittura completata · massimo dei campioni | ms | 23,133 → 17,982 | 0.777× [0.707, 0.992] | 19,009 → 18,066 | 0.950× [0.774, 1.474] | 8,341 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 9,766 → 9,781 | 1.003× [0.995, 1.021] | 10,844 → 10,875 | 1.003× [1.000, 1.051] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,992 | 1.000× [1.000, 1.000] | 1,543 → 1,543 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0200 → 0,0204 | 0.972× [0.838, 1.019] | 0,0209 → 0,0217 | 1.000× [0.985, 1.060] | 0,0157 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 592 → 582 | 0.998× [0.944, 1.058] | 558 → 578 | 1.036× [0.887, 1.088] | 141 |
| CPU di sistema | ms | 24,338 → 31,156 | 1.185× [0.914, 1.311] | 26,835 → 26,090 | 0.994× [0.847, 1.014] | 4,789 |
| CPU totale | ms | 34,668 → 43,521 | 1.153× [0.940, 1.266] | 37,002 → 36,455 | 1.015× [0.850, 1.033] | 6,089 |
| CPU utente | ms | 10,519 → 11,999 | 1.081× [0.995, 1.162] | 10,500 → 10,679 | 1.017× [0.857, 1.136] | 1,336 |
| Occupazione CPU del processo | % | 6,74 → 8,13 | 1.095× [0.912, 1.267] | 7,16 → 7,38 | 1.008× [0.906, 1.088] | 4,92 |
| RSS corrente a fine telemetria | MiB | 9,609 → 9,625 | 1.003× [0.995, 1.022] | 10,688 → 10,719 | 1.003× [1.001, 1.051] | 7 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 15,981 → 15,640 | 0.971× [0.950, 1.001] | 15,725 → 16,444 | 1.053× [0.993, 1.066] | 3,465 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,162 → 10,743 | 1.001× [0.837, 1.073] | 11,006 → 10,629 | 0.992× [0.949, 0.994] | 2,018 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 45 → 49 | 1.089× [0.868, 1.225] | 49 → 51 | 0.981× [0.898, 1.041] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,766 → 9,781 | 1.003× [0.995, 1.021] | 10,844 → 10,875 | 1.003× [1.000, 1.051] | 7,047 |
| Intervallo wall della telemetria | ms | 508,414 → 519,510 | 1.030× [0.999, 1.053] | 516,691 → 494,094 | 0.949× [0.938, 1.007] | 127,381 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,960 |
| Operazioni completate (totale) | op/s | 254,86 → 251,44 | 0.987× [0.981, 1.002] | 248,47 → 250,74 | 1.006× [1.000, 1.020] | 982,27 |
| Operazioni completate, checkpoint finale incluso | op/s | 254,86 → 251,44 | 0.987× [0.981, 1.002] | 248,47 → 250,74 | 1.006× [1.000, 1.020] | 953,33 |
| Scritture completate, checkpoint finale incluso | op/s | 63,72 → 62,86 | 0.987× [0.981, 1.002] | 62,12 → 62,68 | 1.006× [1.000, 1.020] | 238,33 |
| Letture completate | op/s | 191,15 → 188,58 | 0.987× [0.981, 1.002] | 186,35 → 188,05 | 1.006× [1.000, 1.020] | 736,70 |
| Lettura completata · frequenza di servizio | op/s | 32.971,26 → 32.296,53 | 0.980× [0.964, 0.992] | 26.595,52 → 25.146,52 | 0.950× [0.851, 1.020] | 80.273,20 |
| Preparazione | ms | 33,413 → 35,702 | 1.052× [1.005, 1.070] | 56,863 → 59,121 | 1.017× [0.984, 1.112] | 20,647 |
| Durata totale del carico | ms | 502,229 → 509,060 | 1.014× [0.998, 1.019] | 515,159 → 510,494 | 0.994× [0.980, 1.000] | 130,311 |
| Scritture completate | op/s | 63,72 → 62,86 | 0.987× [0.981, 1.002] | 62,12 → 62,68 | 1.006× [1.000, 1.020] | 245,57 |
| Scrittura completata · frequenza di servizio | op/s | 63,73 → 62,87 | 0.987× [0.981, 1.002] | 62,13 → 62,69 | 1.006× [1.000, 1.020] | 245,71 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 31,792 → 28,896 | 1.002× [0.908, 1.034] | 40,375 → 41,188 | 1.033× [1.004, 1.167] | 9,208 |
| Lettura completata · P95 | µs | 82,708 → 48,041 | 0.869× [0.507, 2.882] | 142,125 → 102,041 | 0.744× [0.595, 1.002] | 30,500 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,250 | 1.000× [0.968, 1.200] | 1,041 → 1,041 | 1.001× [0.862, 1.041] | 3,083 |
| Lettura completata · massimo dei campioni | µs | 468,959 → 465,834 | 1.001× [0.803, 1.150] | 447,917 → 540,958 | 1.249× [0.994, 1.787] | 51,209 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,965 → 15,703 | 0.994× [0.981, 1.002] | 15,998 → 15,996 | 1.001× [0.992, 1.001] | 3,986 |
| Scrittura completata · P95 | ms | 16,581 → 18,854 | 1.137× [1.037, 1.275] | 17,962 → 16,973 | 0.945× [0.910, 0.986] | 6,345 |
| Scrittura completata · minimo dei campioni | ms | 13,785 → 13,077 | 0.949× [0.811, 1.156] | 13,043 → 14,981 | 1.149× [1.041, 1.193] | 2,906 |
| Scrittura completata · massimo dei campioni | ms | 16,877 → 19,907 | 1.180× [1.135, 1.292] | 21,920 → 16,980 | 0.822× [0.759, 0.891] | 9,913 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10 → 9,969 | 0.995× [0.994, 1.008] | 11,891 → 11,328 | 1.001× [0.953, 1.080] | 7,281 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,992 | 1.000× [1.000, 1.000] | 1,543 → 1,543 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0223 → 0,0199 | 1.000× [0.894, 1.383] | 0,0233 → 0,0234 | 1.002× [0.836, 1.007] | 0,0246 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 570 → 613 | 1.081× [1.039, 1.081] | 604 → 575 | 0.964× [0.930, 0.983] | 198 |
| CPU di sistema | ms | 23,108 → 23,834 | 1.041× [0.998, 1.043] | 23,617 → 21,975 | 0.976× [0.930, 0.998] | 5,156 |
| CPU totale | ms | 34,722 → 35,686 | 1.035× [0.981, 1.037] | 36,138 → 34,259 | 0.998× [0.948, 1.003] | 6,855 |
| CPU utente | ms | 11,614 → 11,852 | 1.023× [0.949, 1.025] | 11,955 → 12,284 | 0.997× [0.981, 1.060] | 1,699 |
| Occupazione CPU del processo | % | 6,87 → 7,01 | 1.018× [0.983, 1.021] | 7,01 → 6,78 | 1.003× [0.967, 1.003] | 5,52 |
| RSS corrente a fine telemetria | MiB | 9,719 → 9,734 | 1.002× [1.000, 1.005] | 11,547 → 11,141 | 1.001× [0.962, 1.088] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 16,178 → 15,961 | 0.987× [0.981, 1.002] | 15,772 → 15,916 | 1.006× [1.000, 1.020] | 3,387 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 11,085 → 10,260 | 1.019× [0.907, 1.380] | 12,014 → 11,797 | 0.982× [0.836, 1.001] | 3,209 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 64 → 61 | 0.953× [0.894, 1.150] | 77 → 85 | 1.000× [0.927, 1.104] | 8 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10 → 9,969 | 0.995× [0.994, 1.008] | 11,891 → 11,328 | 1.001× [0.953, 1.080] | 7,281 |
| Intervallo wall della telemetria | ms | 502,229 → 509,060 | 1.014× [0.998, 1.019] | 515,159 → 510,494 | 0.994× [0.980, 1.000] | 130,311 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,910 |
| Operazioni completate (totale) | op/s | 507,22 → 522,79 | 1.031× [0.971, 1.055] | 509,50 → 500,53 | 0.965× [0.954, 1.030] | 2.053,64 |
| Operazioni completate, checkpoint finale incluso | op/s | 507,22 → 522,79 | 1.031× [0.971, 1.055] | 509,50 → 500,53 | 0.965× [0.954, 1.030] | 2.005,74 |
| Scritture completate, checkpoint finale incluso | op/s | 63,40 → 65,35 | 1.031× [0.971, 1.055] | 63,69 → 62,57 | 0.965× [0.954, 1.030] | 250,72 |
| Letture completate | op/s | 443,82 → 457,44 | 1.031× [0.971, 1.055] | 445,81 → 437,96 | 0.965× [0.954, 1.030] | 1.796,93 |
| Lettura completata · frequenza di servizio | op/s | 20.010,43 → 19.758,98 | 0.947× [0.811, 0.987] | 17.766,55 → 17.873,25 | 1.004× [0.941, 1.091] | 44.330,87 |
| Preparazione | ms | 33,659 → 33,852 | 1.013× [0.892, 1.042] | 59,305 → 59,430 | 1.002× [0.907, 1.115] | 21,387 |
| Durata totale del carico | ms | 504,712 → 489,678 | 0.970× [0.948, 1.030] | 502,453 → 511,462 | 1.037× [0.971, 1.048] | 124,657 |
| Scritture completate | op/s | 63,40 → 65,35 | 1.031× [0.971, 1.055] | 63,69 → 62,57 | 0.965× [0.954, 1.030] | 256,70 |
| Scrittura completata · frequenza di servizio | op/s | 63,44 → 65,36 | 1.030× [0.971, 1.055] | 63,70 → 62,58 | 0.965× [0.954, 1.030] | 256,90 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 42,874 → 40,917 | 0.954× [0.948, 1.386] | 45,396 → 46,333 | 1.010× [0.851, 1.086] | 12,646 |
| Lettura completata · P95 | µs | 124,500 → 200,750 | 1.677× [0.666, 1.679] | 216,750 → 169,125 | 0.928× [0.641, 0.956] | 74,292 |
| Lettura completata · P99 | µs | 523,959 → 596,500 | 1.020× [0.729, 1.220] | 669,541 → 649,375 | 0.970× [0.930, 0.984] | 119,292 |
| Lettura completata · minimo dei campioni | µs | 1,416 → 1,500 | 1.148× [0.944, 1.161] | 1,291 → 1,166 | 0.999× [0.775, 1.001] | 2,583 |
| Lettura completata · massimo dei campioni | µs | 647,792 → 662,542 | 1.225× [1.023, 1.331] | 692,208 → 709,042 | 0.973× [0.937, 1.122] | 148,791 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 15,991 → 15,009 | 0.939× [0.938, 1.002] | 15,979 → 15,998 | 1.002× [1.000, 1.064] | 3,969 |
| Scrittura completata · P95 | ms | 16,854 → 17,096 | 1.041× [1.006, 1.247] | 19,003 → 17,020 | 0.896× [0.705, 1.231] | 4,041 |
| Scrittura completata · minimo dei campioni | ms | 14,785 → 14,015 | 1.009× [0.868, 1.013] | 13,975 → 14,025 | 1.016× [0.996, 1.084] | 3,062 |
| Scrittura completata · massimo dei campioni | ms | 16,980 → 18,067 | 1.075× [0.964, 1.294] | 19,992 → 17,162 | 0.858× [0.697, 1.190] | 7,651 |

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
| Spazio allocato dal filesystem | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 4,078 → 4,078 | 1.000× [1.000, 1.000] | 5,266 → 5,266 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 10,656 → 10,516 | 0.987× [0.982, 1.009] | 12,391 → 12,375 | 0.997× [0.991, 1.000] | 7,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,992 → 1,992 | 1.000× [1.000, 1.000] | 1,543 → 1,543 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0270 → 0,0278 | 0.987× [0.967, 1.251] | 0,0306 → 0,0298 | 0.930× [0.839, 1.027] | 0,0385 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 671 → 683 | 1.015× [0.962, 1.100] | 710 → 676 | 0.976× [0.931, 1.001] | 303 |
| CPU di sistema | ms | 26,477 → 25,981 | 0.981× [0.837, 1.100] | 24,795 → 25,204 | 1.016× [0.991, 1.062] | 6,823 |
| CPU totale | ms | 42,017 → 41,542 | 0.989× [0.870, 1.115] | 41,285 → 41,565 | 1.007× [0.978, 1.059] | 9,521 |
| CPU utente | ms | 15,540 → 15,561 | 1.001× [0.932, 1.143] | 16,490 → 16,361 | 0.992× [0.960, 1.054] | 2,723 |
| Occupazione CPU del processo | % | 8,33 → 8,37 | 0.960× [0.897, 1.177] | 7,93 → 8,22 | 1.010× [0.944, 1.037] | 7,62 |
| RSS corrente a fine telemetria | MiB | 9,906 → 9,922 | 1.002× [0.998, 1.005] | 11,734 → 11,703 | 0.996× [0.995, 0.999] | 7,703 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 8,125 → 8,125 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 16,098 → 16,593 | 1.031× [0.971, 1.055] | 16,171 → 15,886 | 0.965× [0.954, 1.030] | 3,541 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 13,610 → 13,562 | 0.996× [0.957, 1.185] | 15,370 → 15,065 | 0.974× [0.869, 0.997] | 4,795 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 101 → 102 | 1.010× [0.917, 1.096] | 158 → 152 | 0.974× [0.933, 0.987] | 17 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,656 → 10,516 | 0.987× [0.982, 1.009] | 12,391 → 12,375 | 0.997× [0.991, 1.000] | 7,859 |
| Intervallo wall della telemetria | ms | 504,712 → 489,678 | 0.970× [0.948, 1.030] | 502,453 → 511,462 | 1.037× [0.971, 1.048] | 124,657 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,164 |
| Operazioni completate (totale) | op/s | 125,58 → 124,66 | 0.991× [0.990, 1.007] | 124,25 → 125,16 | 1.003× [0.986, 1.015] | 516,81 |
| Operazioni completate, checkpoint finale incluso | op/s | 125,58 → 124,66 | 0.991× [0.990, 1.007] | 124,25 → 125,16 | 1.003× [0.986, 1.015] | 512,62 |
| Scritture completate, checkpoint finale incluso | op/s | 62,79 → 62,33 | 0.991× [0.990, 1.007] | 62,12 → 62,58 | 1.003× [0.986, 1.015] | 256,31 |
| Letture completate | op/s | 62,79 → 62,33 | 0.991× [0.990, 1.007] | 62,12 → 62,58 | 1.003× [0.986, 1.015] | 258,40 |
| Lettura completata · frequenza di servizio | op/s | 55.915,63 → 57.815,06 | 1.034× [1.004, 1.050] | 44.853,97 → 43.793,20 | 0.972× [0.950, 0.992] | 164.304,79 |
| Preparazione | ms | 27,828 → 28,343 | 0.990× [0.941, 1.019] | 45,715 → 46,375 | 0.994× [0.985, 1.062] | 14,727 |
| Durata totale del carico | s | 2,038 → 2,054 | 1.009× [0.993, 1.010] | 2,060 → 2,045 | 0.997× [0.985, 1.014] | 0,495 |
| Scritture completate | op/s | 62,79 → 62,33 | 0.991× [0.990, 1.007] | 62,12 → 62,58 | 1.003× [0.986, 1.015] | 258,40 |
| Scrittura completata · frequenza di servizio | op/s | 62,79 → 62,33 | 0.991× [0.990, 1.007] | 62,13 → 62,58 | 1.003× [0.986, 1.015] | 258,46 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 20,271 → 20,354 | 1.004× [0.998, 1.015] | 28,313 → 27,833 | 0.986× [0.957, 0.992] | 5,542 |
| Lettura completata · P95 | µs | 36,917 → 31,375 | 0.791× [0.774, 1.102] | 41,708 → 49,333 | 1.138× [0.995, 1.204] | 8,958 |
| Lettura completata · P99 | µs | 66,792 → 92,458 | 1.527× [0.892, 1.775] | 103,083 → 100,291 | 0.973× [0.869, 1.005] | 15,125 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,250 | 1.000× [1.000, 1.069] | 1,292 → 1,292 | 1.000× [0.967, 1.066] | 5,208 |
| Lettura completata · massimo dei campioni | µs | 346 → 277,292 | 0.811× [0.773, 0.993] | 342,333 → 357,792 | 1.045× [0.994, 1.103] | 29,750 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 15,992 → 16,005 | 1.001× [1.000, 1.001] | 15,999 → 15,999 | 1.000× [0.999, 1.002] | 3,977 |
| Scrittura completata · P95 | ms | 16,939 → 16,975 | 1.028× [0.987, 1.063] | 16,955 → 16,939 | 0.992× [0.991, 1.025] | 4,376 |
| Scrittura completata · P99 | ms | 20,265 → 18,116 | 0.894× [0.849, 1.032] | 18,187 → 18,025 | 0.986× [0.909, 0.991] | 7,576 |
| Scrittura completata · minimo dei campioni | ms | 14,000 → 13,960 | 0.996× [0.920, 1.070] | 13,945 → 12,054 | 0.911× [0.864, 1.000] | 2,809 |
| Scrittura completata · massimo dei campioni | ms | 22,828 → 23,618 | 1.035× [0.866, 1.045] | 22,576 → 23,010 | 1.043× [0.801, 1.045] | 9,969 |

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
| Spazio allocato dal filesystem | MiB | 13,094 → 13 | 0.993× [0.993, 1.000] | 13,172 → 13,266 | 1.007× [1.000, 1.007] | 0,020 |
| File principale | MiB | 12,281 → 12,281 | 1.000× [1.000, 1.000] | 12,547 → 12,547 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,344 → 8,328 | 0.996× [0.989, 1.022] | 8,828 → 8,828 | 1.000× [0.972, 1.007] | 6,984 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,646 → 2,646 | 1.000× [1.000, 1.000] | 2,590 → 2,590 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0175 → 0,0181 | 1.031× [0.992, 1.069] | 0,0174 → 0,0175 | 0.999× [0.997, 1.005] | 0,0147 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.232 → 2.239 | 1.004× [1.000, 1.037] | 2.269 → 2.240 | 0.987× [0.976, 0.997] | 529 |
| CPU di sistema | ms | 83,911 → 89,947 | 1.042× [1.007, 1.149] | 86,116 → 86,529 | 0.987× [0.983, 1.125] | 18,173 |
| CPU totale | ms | 124,362 → 132,592 | 1.039× [1.012, 1.137] | 127,177 → 128,298 | 0.992× [0.984, 1.105] | 22,740 |
| CPU utente | ms | 40,451 → 42,645 | 1.032× [1.025, 1.114] | 41,061 → 41,769 | 1.002× [0.988, 1.063] | 4,567 |
| Occupazione CPU del processo | % | 6,10 → 6,46 | 1.047× [1.004, 1.126] | 6,30 → 6,25 | 1.007× [0.988, 1.090] | 4,59 |
| RSS corrente a fine telemetria | MiB | 8,188 → 8,172 | 0.996× [0.989, 1.023] | 8,672 → 8,672 | 1.000× [0.972, 1.007] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 32,500 → 32,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 15,943 → 15,826 | 0.991× [0.990, 1.007] | 15,773 → 15,890 | 1.003× [0.986, 1.015] | 3,541 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 35,580 → 37,069 | 1.024× [1.001, 1.079] | 35,910 → 35,581 | 0.995× [0.990, 1.010] | 7,291 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 46 → 45 | 0.978× [0.915, 1.349] | 49 → 50 | 1.021× [0.820, 1.041] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,344 → 8,328 | 0.996× [0.989, 1.022] | 8,828 → 8,828 | 1.000× [0.972, 1.007] | 6,984 |
| Intervallo wall della telemetria | s | 2,038 → 2,054 | 1.009× [0.993, 1.010] | 2,060 → 2,045 | 0.997× [0.985, 1.014] | 0,495 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,505 → 15,426 | 1.042× [0.995, 1.068] | 15,387 → 17,232 | 1.120× [1.109, 1.123] | 8,353 |
| Commit | ms | 15,505 → 15,426 | 1.042× [0.995, 1.068] | 15,387 → 17,232 | 1.120× [1.109, 1.123] | 4,246 |
| Caricamento con tutte le fasi previste | ms | 16,356 → 16,221 | 1.040× [0.992, 1.066] | 34,138 → 36,226 | 1.093× [1.034, 1.112] | 8,854 |
| Righe, tutte le fasi previste | righe/s | 61.140,0 → 61.648,0 | 0.961× [0.938, 1.008] | 29.292,9 → 27.604,7 | 0.915× [0.899, 0.967] | 112.939,1 |
| Consolidamento | ms | — | — | 17,494 → 18,694 | 1.069× [0.958, 1.111] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 270.899,93 → 256.370,81 | 0.824× [0.769, 0.946] | 252.640,09 → 190.483,45 | 0.914× [0.512, 0.949] | 233.481,20 |
| Caricamento durevole | ms | 16,356 → 16,221 | 1.040× [0.992, 1.066] | 16,227 → 18,128 | 1.117× [1.114, 1.121] | 8,854 |
| Righe durevoli | righe/s | 61.140,0 → 61.648,0 | 0.961× [0.938, 1.008] | 61.626,5 → 55.162,3 | 0.895× [0.892, 0.898] | 112.939,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.318,46 → 41.407,87 | 0.906× [0.718, 0.916] | 40.886,08 → 41.193,97 | 1.003× [0.910, 1.107] | 53.956,64 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 303.067,04 → 234.841,01 | 0.765× [0.566, 0.781] | 236.686,39 → 231.192,49 | 0.977× [0.944, 1.203] | 28.228,33 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 223.453,70 → 162.390,39 | 0.805× [0.727, 0.820] | 176.991,15 → 145.806,60 | 0.860× [0.733, 1.016] | 7.523,05 |
| Caricamento SQL | µs | 851,167 → 842,666 | 1.015× [0.934, 1.042] | 871,959 → 945,584 | 1.084× [1.067, 1.179] | 507,208 |
| Righe caricate | righe/s | 1.174.857,6 → 1.186.709,8 | 0.985× [0.959, 1.071] | 1.146.842,9 → 1.057.547,5 | 0.922× [0.848, 0.937] | 1.971.577,7 |
| Apertura e DDL | ms | 22,194 → 22,570 | 1.054× [1.017, 1.057] | 24,452 → 24,402 | 0.979× [0.948, 1.182] | 9,729 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 436.376,33 → 454.504,14 | 1.042× [0.666, 1.331] | 405.383,49 → 465.159,55 | 1.070× [0.943, 1.147] | 214.684,41 |
| Riapertura | ms | 3,773 → 0,256 | 0.079× [0.067, 0.095] | 3,609 → 0,366 | 0.101× [0.100, 0.128] | 0,732 |
| Transazione con rollback | µs | 41,792 → 41,500 | 1.150× [0.947, 1.182] | 45,917 → 56,500 | 1.176× [1.154, 1.230] | 16,458 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 90.225,02 → 89.418,24 | 0.991× [0.872, 1.016] | 66.226,04 → 94.636,03 | 1.429× [1.112, 1.577] | 34.266,06 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 77,083 → 80,666 | 1.082× [1.016, 1.096] | 81,292 → 123,542 | 1.458× [1.029, 1.647] | 17,791 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,333 → 1,542 | 1.276× [1.094, 2.413] | 1,417 → 1,417 | 1.000× [0.872, 1.032] | 3,750 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1 → 1,209 | 1.292× [1.115, 1.320] | 1,125 → 1,083 | 0.926× [0.907, 1.039] | 3,334 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 10,125 → 10,167 | 1.215× [0.934, 1.258] | 10,708 → 13,292 | 1.160× [1.000, 2.055] | 6,125 |
| Equi-JOIN · prima chiamata | µs | 71,625 → 71,167 | 0.994× [0.952, 1.012] | 80,208 → 80,458 | 0.978× [0.871, 1.006] | 36,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 20,834 → 21,500 | 1.056× [0.963, 1.210] | 21,208 → 24,458 | 1.153× [0.968, 1.343] | 18,292 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,208 → 16,750 | 1.179× [1.171, 1.323] | 16,125 → 16,041 | 0.995× [0.851, 1.010] | 16,125 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,750 → 34,167 | 1.043× [0.936, 1.621] | 41,583 → 32,208 | 0.831× [0.721, 1.042] | 24,792 |
| SUM filtrata · prima chiamata | µs | 107,417 → 126,750 | 1.170× [1.139, 1.189] | 165,042 → 178,041 | 1.079× [0.968, 1.180] | 46,375 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,917 → 4,459 | 2.433× [1.152, 2.731] | 2,292 → 2,250 | 0.982× [0.801, 1.000] | 35,084 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,708 → 2 | 1.171× [1.171, 1.429] | 2 → 1,750 | 0.875× [0.840, 0.936] | 34,375 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,791 → 12,375 | 1.880× [1.123, 2.033] | 11,167 → 10,833 | 0.970× [0.534, 1.475] | 38,125 |
| GROUP BY COUNT · prima chiamata | µs | 209 → 235,208 | 1.119× [1.023, 1.131] | 258,167 → 248,541 | 0.950× [0.799, 1.037] | 151,042 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,250 → 3,542 | 1.250× [1.090, 1.671] | 4,084 → 3,667 | 0.939× [0.641, 0.978] | 131,958 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3 → 3,416 | 1.200× [1.093, 1.278] | 3,375 → 3,292 | 0.987× [0.868, 1.012] | 128,958 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 9,250 → 11,792 | 1.215× [1.199, 1.775] | 9,833 → 16,667 | 1.420× [1.227, 2.084] | 139,792 |
| Ricerca puntuale · prima chiamata | µs | 46,792 → 54,667 | 1.179× [1.134, 1.218] | 87,542 → 87,792 | 1.040× [0.940, 1.055] | 9,209 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,209 → 1,459 | 1.137× [1.030, 1.449] | 1,584 → 1,375 | 0.947× [0.846, 0.969] | 4,500 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,125 → 1,375 | 1.185× [1.064, 1.407] | 1,417 → 1,333 | 0.999× [0.889, 1.000] | 4,166 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,708 → 5 | 0.898× [0.553, 1.176] | 5,417 → 5,166 | 0.892× [0.877, 1.763] | 5,458 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,750 → 73,084 | 1.032× [0.930, 1.068] | 117,250 → 116,750 | 0.973× [0.909, 1.000] | 36,083 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,459 → 10 | 0.996× [0.790, 1.143] | 12,417 → 9 | 0.664× [0.638, 0.761] | 30,291 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,792 → 9,292 | 1.067× [0.938, 1.173] | 9,334 → 8,375 | 0.875× [0.696, 0.962] | 25,750 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15,250 → 16,500 | 1.097× [0.997, 1.226] | 21,458 → 16,292 | 0.759× [0.602, 1.035] | 31,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 336 → 336 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,578 → 7,641 | 1.015× [1.006, 1.029] | 7,562 → 7,641 | 1.012× [1.004, 1.029] | 6,688 |
| Picco RSS, consolidamento | MiB | — | — | 7,953 → 8,047 | 1.008× [0.983, 1.018] | — |
| Picco RSS, caricamento sql | MiB | 7,047 → 7,141 | 1.018× [1.011, 1.022] | 7,031 → 7,141 | 1.016× [1.011, 1.024] | 6,688 |
| File principale | KiB | 336 → 336 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 344,06 → 344,06 | 1.000× [1.000, 1.000] | 622,59 → 622,59 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,516 | 1.005× [1.002, 1.005] | 6,500 → 6,516 | 1.005× [1.002, 1.005] | 6,578 |
| Picco RSS | MiB | 8,453 → 8,484 | 1.007× [1.004, 1.020] | 8,828 → 9 | 1.011× [0.970, 1.019] | 6,953 |
| Picco RSS, riapertura | MiB | 8,453 → 8,484 | 1.007× [1.004, 1.022] | 8,828 → 9 | 1.011× [0.970, 1.021] | 6,953 |
| Picco RSS, transazione con rollback | MiB | 8,438 → 8,438 | 1.007× [1.000, 1.022] | 8,797 → 8,891 | 1.004× [0.970, 1.011] | 6,906 |
| RSS corrente | MiB | 8,453 → 8,484 | 1.007× [1.004, 1.020] | 8,828 → 9 | 1.011× [0.970, 1.019] | 6,953 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,226 → 2,226 | 1.000× [1.000, 1.000] | 2,296 → 2,296 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 31,915 → 31,915 | 1.000× [1.000, 1.000] | 59,563 → 59,563 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2394 → 0,2247 | 0.939× [0.834, 0.950] | 0,1938 → 0,1701 | 0.802× [0.680, 0.877] | 0,4781 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 44 → 41 | 0.909× [0.896, 0.953] | 64 → 59 | 0.922× [0.866, 1.000] | 22 |
| CPU totale per riga logica del carico | ns/riga | 4.957 → 5.110 | 1.029× [0.986, 1.031] | 7.790 → 8.411 | 1.080× [1.000, 1.108] | 4.767 |
| CPU di sistema | ms | 3,308 → 3,384 | 1.010× [0.979, 1.023] | 5,123 → 5,568 | 1.087× [1.004, 1.115] | 2,456 |
| CPU totale | ms | 4,957 → 5,110 | 1.029× [0.986, 1.031] | 7,790 → 8,411 | 1.080× [1.000, 1.108] | 4,767 |
| CPU utente | ms | 1,649 → 1,760 | 1.047× [1.006, 1.068] | 2,667 → 2,843 | 1.066× [0.990, 1.095] | 2,311 |
| Occupazione CPU del processo | % | 11,92 → 12,86 | 1.079× [1.007, 1.093] | 12,59 → 13,94 | 1.044× [0.999, 1.127] | 22,75 |
| RSS corrente a fine telemetria | MiB | 8,453 → 8,484 | 1.007× [1.004, 1.020] | 8,828 → 9 | 1.011× [0.970, 1.019] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 0,730 → 0,730 | 1.000× [1.000, 1.000] | 1,363 → 1,363 | 1.000× [1.000, 1.000] | 0,141 |
| Velocità di scrittura attribuita | MiB/s | 17,285 → 18,352 | 1.047× [1.021, 1.062] | 21,661 → 21,719 | 0.999× [0.942, 1.043] | 6,707 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,053 → 8,943 | 0.884× [0.816, 0.907] | 12,199 → 10,259 | 0.841× [0.681, 0.851] | 10,104 |
| Energia attribuita per riga logica del carico | nJ/riga | 10.053,03 → 8.943,29 | 0.884× [0.816, 0.907] | 12.198,56 → 10.258,74 | 0.841× [0.681, 0.851] | 10.103,54 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 193 → 194 | 1.016× [1.005, 1.051] | 217 → 227 | 1.023× [0.925, 1.046] | 102 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,453 → 8,484 | 1.007× [1.004, 1.020] | 8,828 → 9 | 1.011× [0.970, 1.019] | 6,953 |
| Intervallo wall della telemetria | ms | 42,260 → 39,802 | 0.956× [0.942, 0.979] | 62,938 → 62,770 | 1.001× [0.958, 1.061] | 20,968 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,382 → 20,420 | 1.106× [0.963, 1.111] | 20,439 → 19,340 | 0.993× [0.727, 1.037] | 8,063 |
| Commit | ms | 19,382 → 20,420 | 1.106× [0.963, 1.111] | 20,439 → 19,340 | 0.993× [0.727, 1.037] | 3,375 |
| Caricamento con tutte le fasi previste | ms | 22,254 → 23,279 | 1.091× [0.960, 1.095] | 46,266 → 46,232 | 0.999× [0.880, 1.040] | 12,791 |
| Righe, tutte le fasi previste | righe/s | 449.364,1 → 429.575,6 | 0.917× [0.913, 1.041] | 216.143,0 → 216.301,2 | 1.001× [0.962, 1.137] | 781.825,1 |
| Consolidamento | ms | — | — | 23,087 → 23,982 | 1.039× [1.007, 1.043] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 300.769,97 → 302.279,19 | 0.968× [0.955, 1.084] | 298.489,64 → 310.867,94 | 1.039× [0.872, 1.192] | 207.236,71 |
| Caricamento durevole | ms | 22,254 → 23,279 | 1.091× [0.960, 1.095] | 23,272 → 22,250 | 0.991× [0.754, 1.037] | 12,791 |
| Righe durevoli | righe/s | 449.364,1 → 429.575,6 | 0.917× [0.913, 1.041] | 429.708,6 → 449.445,8 | 1.009× [0.964, 1.326] | 781.825,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.827,67 → 52.470,85 | 1.083× [1.027, 1.126] | 49.322,31 → 51.902,75 | 1.020× [0.974, 1.151] | 53.691,85 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 309.291,10 → 286.418,06 | 0.926× [0.782, 1.017] | 301.531,78 → 363.662,81 | 1.217× [1.206, 1.296] | 3.344,95 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 215.433,67 → 180.459,81 | 0.813× [0.789, 0.920] | 242.895,31 → 212.008,14 | 0.852× [0.837, 0.918] | 778,85 |
| Caricamento SQL | ms | 2,953 → 2,852 | 0.990× [0.946, 0.995] | 2,959 → 2,933 | 0.992× [0.976, 1.035] | 4,690 |
| Righe caricate | righe/s | 3.386.243,4 → 3.506.208,1 | 1.010× [1.005, 1.058] | 3.379.281,4 → 3.409.091,3 | 1.008× [0.966, 1.025] | 2.131.988,0 |
| Apertura e DDL | ms | 23,676 → 23,956 | 1.004× [0.988, 1.025] | 23,327 → 23,022 | 0.987× [0.968, 0.998] | 8,345 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 430.070,53 → 535.790,83 | 0.982× [0.894, 1.298] | 510.673,07 → 406.801,72 | 0.783× [0.781, 1.017] | 207.615,33 |
| Riapertura | ms | 3,816 → 0,220 | 0.057× [0.056, 0.061] | 4,587 → 0,222 | 0.052× [0.048, 0.060] | 0,673 |
| Transazione con rollback | µs | 36,666 → 38,250 | 1.020× [0.985, 1.043] | 37,875 → 33,125 | 0.875× [0.856, 0.995] | 30,333 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 94.784,93 → 98.440,70 | 1.067× [0.976, 1.151] | 91.116,17 → 91.601,93 | 1.032× [0.936, 1.111] | 33.352,01 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 79,667 → 79,542 | 0.979× [0.977, 1.012] | 73,167 → 74,917 | 1.048× [0.998, 1.068] | 15,417 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,416 → 1,375 | 1.064× [0.941, 2.056] | 1,333 → 1,333 | 1.000× [0.390, 1.064] | 4,667 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,042 → 1,042 | 1.039× [0.919, 1.088] | 0,959 → 0,959 | 1.086× [0.709, 1.151] | 4,250 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 9,209 → 8,541 | 0.995× [0.858, 1.018] | 8,791 → 9,500 | 1.081× [1.029, 1.104] | 5,875 |
| Equi-JOIN · prima chiamata | µs | 67,250 → 62,750 | 0.917× [0.895, 1.079] | 68,125 → 64 | 0.941× [0.939, 0.951] | 35,209 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,750 → 17 | 0.948× [0.852, 0.993] | 17,500 → 15,709 | 0.917× [0.885, 1.217] | 17,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,875 → 13,917 | 1.012× [0.852, 1.057] | 13,875 → 13,708 | 0.982× [0.958, 1.046] | 16,166 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,667 → 27,708 | 0.875× [0.738, 1.032] | 34,750 → 29 | 0.841× [0.733, 0.947] | 22,667 |
| SUM filtrata · prima chiamata | µs | 709,292 → 713,833 | 1.006× [0.999, 1.013] | 773,500 → 751,542 | 0.972× [0.969, 0.975] | 309,292 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,792 → 2 | 1.140× [0.935, 1.170] | 1,750 → 1,750 | 1.000× [1.000, 1.023] | 298,667 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,500 → 1,625 | 1.083× [0.948, 1.111] | 1,583 → 1,583 | 1.000× [0.973, 1.055] | 297,208 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,833 → 10,375 | 1.175× [0.763, 1.552] | 9,625 → 6,750 | 0.705× [0.626, 0.710] | 301,666 |
| GROUP BY COUNT · prima chiamata | ms | 1,688 → 1,601 | 0.960× [0.929, 0.962] | 1,775 → 1,667 | 0.939× [0.913, 0.972] | 1,325 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,005 | 1.376× [1.114, 1.388] | 0,003 → 0,004 | 1.250× [1.084, 1.294] | 1,283 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.111× [1.016, 1.130] | 0,003 → 0,003 | 1.015× [1.000, 1.016] | 1,281 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,011 | 1.202× [1.056, 1.554] | 0,009 → 0,009 | 1.089× [0.922, 1.125] | 1,290 |
| Ricerca puntuale · prima chiamata | µs | 49,500 → 47,459 | 0.992× [0.956, 1.005] | 73,375 → 73,708 | 1.007× [0.975, 1.020] | 9,541 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,208 → 1,292 | 1.106× [1.070, 1.700] | 1,292 → 1,334 | 1.033× [0.968, 1.161] | 4,625 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,042 → 1,166 | 1.080× [1.036, 1.120] | 1,167 → 1,208 | 1.000× [1.000, 1.074] | 4,333 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,959 → 4,208 | 0.820× [0.593, 0.971] | 4,666 → 4,500 | 0.946× [0.923, 1.663] | 5,708 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 68,666 → 63,583 | 0.926× [0.912, 0.981] | 101,334 → 103,167 | 0.977× [0.933, 1.220] | 35,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,208 → 8,500 | 0.936× [0.923, 1.121] | 10,792 → 9,417 | 0.888× [0.816, 1.043] | 29,875 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,250 → 8,291 | 0.985× [0.957, 1.052] | 8,625 → 8,875 | 1.029× [0.788, 1.053] | 27,250 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 15,708 → 14,500 | 0.923× [0.793, 0.931] | 15,250 → 15,917 | 1.151× [0.956, 1.162] | 33,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,125 → 1,125 | 1.000× [1.000, 1.000] | 2,312 → 2,312 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 8,859 → 8,953 | 1.009× [1.005, 1.012] | 8,875 → 8,969 | 1.011× [1.002, 1.014] | 6,828 |
| Picco RSS, consolidamento | MiB | — | — | 9,828 → 9,953 | 1.013× [1.000, 1.016] | — |
| Picco RSS, caricamento sql | MiB | 7,109 → 7,203 | 1.013× [1.007, 1.013] | 7,125 → 7,203 | 1.013× [1.007, 1.013] | 6,828 |
| File principale | MiB | 1,125 → 1,125 | 1.000× [1.000, 1.000] | 2,312 → 2,312 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 117,96 → 117,96 | 1.000× [1.000, 1.000] | 242,48 → 242,48 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,516 | 1.002× [1.002, 1.005] | 6,500 → 6,516 | 1.002× [1.002, 1.007] | 6,578 |
| Picco RSS | MiB | 9,766 → 9,797 | 1.005× [0.991, 1.008] | 10,766 → 10,750 | 1.000× [0.997, 1.004] | 7,422 |
| Picco RSS, riapertura | MiB | 9,766 → 9,797 | 1.005× [0.992, 1.008] | 10,750 → 10,750 | 1.000× [0.999, 1.004] | 7,328 |
| Picco RSS, transazione con rollback | MiB | 9,719 → 9,766 | 1.005× [0.992, 1.010] | 10,734 → 10,719 | 1.001× [0.996, 1.004] | 7,312 |
| RSS corrente | MiB | 9,766 → 9,797 | 1.005× [0.991, 1.008] | 10,766 → 10,750 | 1.000× [0.997, 1.004] | 7,422 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,465 → 2,465 | 1.000× [1.000, 1.000] | 2,465 → 2,465 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 12,117 → 12,117 | 1.000× [1.000, 1.000] | 24,900 → 24,900 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3714 → 0,3048 | 0.828× [0.805, 0.856] | 0,3846 → 0,3527 | 0.913× [0.896, 0.998] | 0,9103 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 47 → 44 | 0.917× [0.915, 0.957] | 70 → 68 | 0.972× [0.971, 0.986] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.200,40 → 1.180,60 | 0.982× [0.979, 1.005] | 1.974,10 → 1.978 | 1.003× [0.989, 1.012] | 1.795,30 |
| CPU di sistema | ms | 4,957 → 4,882 | 0.985× [0.968, 1.008] | 7,836 → 7,864 | 1.005× [0.976, 1.033] | 2,981 |
| CPU totale | ms | 12,004 → 11,806 | 0.982× [0.979, 1.005] | 19,741 → 19,780 | 1.003× [0.989, 1.012] | 17,953 |
| CPU utente | ms | 7,029 → 6,957 | 0.992× [0.974, 1.002] | 11,905 → 11,875 | 0.998× [0.997, 1.001] | 15,075 |
| Occupazione CPU del processo | % | 22,59 → 23,19 | 1.045× [1.012, 1.058] | 25,34 → 27,15 | 1.056× [1.036, 1.165] | 56,09 |
| RSS corrente a fine telemetria | MiB | 9,766 → 9,797 | 1.005× [0.991, 1.008] | 10,766 → 10,750 | 1.000× [0.997, 1.004] | 7,406 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,773 → 2,773 | 1.000× [1.000, 1.000] | 5,699 → 5,699 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 52,652 → 54,553 | 1.040× [1.030, 1.081] | 73,298 → 78,219 | 1.067× [1.033, 1.151] | 10,740 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,624 → 15,534 | 0.792× [0.781, 0.796] | 29,708 → 25,695 | 0.867× [0.855, 0.867] | 29,134 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.962,37 → 1.553,42 | 0.792× [0.781, 0.796] | 2.970,80 → 2.569,52 | 0.867× [0.855, 0.867] | 2.913,43 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 277 → 278 | 1.007× [0.975, 1.014] | 341 → 339 | 0.997× [0.994, 1.006] | 132 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 9,766 → 9,797 | 1.005× [0.991, 1.008] | 10,766 → 10,750 | 1.000× [0.997, 1.004] | 7,422 |
| Intervallo wall della telemetria | ms | 52,675 → 50,839 | 0.961× [0.925, 0.970] | 77,754 → 72,863 | 0.937× [0.869, 0.968] | 32,007 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 22,995 → 23,057 | 0.981× [0.970, 1.045] | 22,864 → 23,037 | 1.008× [0.975, 1.064] | 11,961 |
| Commit | ms | 22,995 → 23,057 | 0.981× [0.970, 1.045] | 22,864 → 23,037 | 1.008× [0.975, 1.064] | 6,400 |
| Caricamento con tutte le fasi previste | ms | 52,763 → 52,797 | 0.982× [0.979, 1.060] | 83,921 → 84,789 | 0.989× [0.986, 1.048] | 41,853 |
| Righe, tutte le fasi previste | righe/s | 189.525,3 → 189.405,1 | 1.018× [0.943, 1.021] | 119.159,4 → 117.939,9 | 1.011× [0.954, 1.014] | 238.930,3 |
| Consolidamento | ms | — | — | 32,007 → 31,990 | 1.001× [0.937, 1.031] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 430.144,53 → 439.560,44 | 1.022× [0.918, 1.033] | 430.033,54 → 439.521,80 | 1.121× [0.912, 1.263] | 75.043,53 |
| Caricamento durevole | ms | 52,763 → 52,797 | 0.982× [0.979, 1.060] | 52,731 → 52,761 | 1.017× [0.982, 1.058] | 41,853 |
| Righe durevoli | righe/s | 189.525,3 → 189.405,1 | 1.018× [0.943, 1.021] | 189.642,4 → 189.533,8 | 0.983× [0.945, 1.019] | 238.930,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.977,23 → 50.356,52 | 0.998× [0.950, 1.111] | 53.981,11 → 54.594,69 | 1.012× [0.919, 1.056] | 55.504,37 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 318.329,41 → 308.489,63 | 0.949× [0.936, 1.256] | 319.121,78 → 389.620,51 | 1.113× [1.023, 1.336] | 3.148,45 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 223.025,11 → 261.437,91 | 1.172× [0.948, 1.355] | 207.978,04 → 224.709,00 | 1.016× [0.979, 1.196] | 773,43 |
| Caricamento SQL | ms | 30,150 → 29,740 | 0.986× [0.983, 1.072] | 30,074 → 29,846 | 0.987× [0.983, 1.096] | 29,799 |
| Righe caricate | righe/s | 331.670,4 → 336.249,4 | 1.014× [0.933, 1.017] | 332.518,7 → 335.049,1 | 1.013× [0.912, 1.018] | 335.583,6 |
| Apertura e DDL | ms | 22,288 → 23,025 | 1.031× [1.006, 1.099] | 23,266 → 24,130 | 1.037× [1.026, 1.105] | 9,188 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 326.094,05 → 337.063,50 | 0.997× [0.876, 1.277] | 245.386,73 → 322.559,83 | 1.362× [1.179, 1.486] | 45.283,29 |
| Riapertura | ms | 4,580 → 0,234 | 0.051× [0.051, 0.051] | 3,793 → 0,221 | 0.063× [0.049, 0.109] | 0,742 |
| Transazione con rollback | µs | 43,792 → 40,125 | 0.890× [0.858, 0.916] | 42,625 → 39 | 0.915× [0.858, 1.007] | 16,916 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.081,92 → 29.917,91 | 1.105× [1.054, 1.115] | 27.106,44 → 29.925,07 | 1.104× [1.017, 1.138] | 7.314,84 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 90 → 81,500 | 0.911× [0.906, 0.943] | 82,083 → 78,667 | 0.940× [0.927, 1.018] | 32,708 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,334 → 1,334 | 1.031× [0.942, 1.036] | 1,333 → 1,250 | 0.938× [0.935, 0.970] | 13,209 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,042 → 0,916 | 0.879× [0.879, 1.001] | 1,042 → 0,917 | 0.880× [0.879, 0.923] | 12,292 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,750 → 4,458 | 0.907× [0.851, 1.046] | 4,417 → 4,667 | 1.048× [1.036, 1.057] | 14,250 |
| Equi-JOIN · prima chiamata | µs | 67,709 → 61,792 | 0.911× [0.886, 0.946] | 71,167 → 63,875 | 0.923× [0.892, 0.972] | 37,959 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17 → 16,625 | 0.978× [0.978, 1.028] | 16,375 → 16,959 | 1.024× [0.955, 1.107] | 17,167 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,750 → 14,167 | 1.030× [0.950, 1.190] | 14,042 → 13,459 | 1.019× [0.952, 1.068] | 15,375 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,833 → 27,958 | 0.852× [0.818, 0.945] | 31,083 → 26 | 0.836× [0.804, 0.979] | 21,625 |
| SUM filtrata · prima chiamata | µs | 943,542 → 824,666 | 0.894× [0.861, 0.895] | 782,625 → 749,042 | 0.953× [0.948, 0.984] | 334,792 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,625 | 0.929× [0.929, 0.977] | 1,708 → 1,667 | 0.976× [0.927, 1.050] | 317,208 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,417 → 1,583 | 1.055× [1.000, 1.205] | 1,541 → 1,541 | 1.001× [1.000, 1.055] | 315,792 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,958 → 9,250 | 1.383× [0.874, 1.470] | 8,834 → 6,333 | 0.792× [0.616, 0.974] | 317,958 |
| GROUP BY COUNT · prima chiamata | ms | 1,854 → 1,711 | 0.935× [0.918, 0.958] | 1,719 → 1,649 | 0.959× [0.913, 0.978] | 1,324 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.805× [0.631, 1.139] | 0,004 → 0,003 | 0.913× [0.622, 0.988] | 1,291 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.969× [0.887, 1.000] | 0,003 → 0,003 | 0.972× [0.958, 0.985] | 1,289 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.898× [0.742, 0.921] | 0,008 → 0,009 | 1.025× [1.020, 1.319] | 1,306 |
| Ricerca puntuale · prima chiamata | µs | 50,625 → 49,125 | 0.965× [0.949, 1.050] | 106,083 → 109,334 | 1.004× [0.998, 1.050] | 32,333 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,208 → 2,208 | 0.981× [0.914, 1.038] | 3,833 → 2,375 | 0.620× [0.606, 0.647] | 21,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2 | 1.000× [0.940, 1.062] | 2,125 → 2,042 | 0.922× [0.875, 1.041] | 19,291 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,250 → 5,750 | 0.972× [0.595, 1.400] | 7,042 → 5,750 | 0.817× [0.748, 0.971] | 24,375 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 162,416 → 158,375 | 0.977× [0.886, 1.010] | 252,666 → 246,583 | 0.958× [0.896, 1.069] | 168,375 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,833 → 31,833 | 0.941× [0.935, 0.947] | 32,833 → 32,125 | 0.978× [0.926, 1.009] | 135,250 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32,375 → 31,417 | 0.977× [0.956, 0.984] | 31,750 → 31,459 | 0.991× [0.988, 1.019] | 133 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 50,750 → 37,166 | 0.738× [0.732, 0.901] | 52,875 → 37,458 | 0.707× [0.704, 0.946] | 141,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 2,156 → 1,594 | 0.739× [0.739, 0.739] | 3,594 → 3,031 | 0.843× [0.843, 0.843] | 0,895 |
| Picco RSS, commit | MiB | 11,531 → 11,141 | 0.967× [0.965, 0.969] | 11,516 → 11,141 | 0.966× [0.965, 0.969] | 8,047 |
| Picco RSS, consolidamento | MiB | — | — | 13,297 → 12,891 | 0.969× [0.967, 0.973] | — |
| Picco RSS, caricamento sql | MiB | 7,484 → 7,688 | 1.029× [1.023, 1.029] | 7,500 → 7,688 | 1.025× [1.021, 1.029] | 8,047 |
| File principale | MiB | 2,156 → 1,594 | 0.739× [0.739, 0.739] | 3,594 → 3,031 | 0.843× [0.843, 0.843] | 0,895 |
| File principale per riga | B/riga | 226,10 → 167,12 | 0.739× [0.739, 0.739] | 376,83 → 317,85 | 0.843× [0.843, 0.843] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,578 | 1.010× [1.007, 1.012] | 6,516 → 6,562 | 1.010× [1.005, 1.012] | 6,594 |
| Picco RSS | MiB | 12,812 → 12,250 | 0.957× [0.946, 0.959] | 14,719 → 14,031 | 0.956× [0.950, 0.961] | 8,812 |
| Picco RSS, riapertura | MiB | 12,812 → 12,250 | 0.957× [0.946, 0.959] | 14,719 → 14,031 | 0.957× [0.950, 0.961] | 8,719 |
| Picco RSS, transazione con rollback | MiB | 12,781 → 12,203 | 0.956× [0.945, 0.957] | 14,703 → 14 | 0.956× [0.951, 0.960] | 8,703 |
| RSS corrente | MiB | 12,812 → 12,250 | 0.957× [0.946, 0.959] | 14,719 → 14,031 | 0.956× [0.950, 0.961] | 8,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,319 → 3,784 | 1.140× [1.140, 1.140] | 3,590 → 3,885 | 1.082× [1.082, 1.082] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,127 → 2,635 | 0.843× [0.843, 0.843] | 5,637 → 5,146 | 0.913× [0.913, 0.913] | 0,828 |
| Potenza media attribuita | W | 0,7379 → 0,7014 | 0.951× [0.933, 0.982] | 0,6780 → 0,6532 | 0.966× [0.907, 0.974] | 1,0721 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 50 → 46 | 0.920× [0.900, 0.923] | 75 → 71 | 0.947× [0.933, 0.959] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.232,50 → 4.126,60 | 0.975× [0.973, 1.038] | 5.584,10 → 5.496,90 | 0.983× [0.974, 1.044] | 4.796,60 |
| CPU di sistema | ms | 8,370 → 7,966 | 0.952× [0.946, 0.955] | 13,778 → 13,122 | 0.967× [0.928, 0.969] | 6,563 |
| CPU totale | ms | 42,325 → 41,266 | 0.975× [0.973, 1.038] | 55,841 → 54,969 | 0.983× [0.974, 1.044] | 47,966 |
| CPU utente | ms | 33,895 → 33,231 | 0.979× [0.979, 1.061] | 41,744 → 41,622 | 0.989× [0.987, 1.069] | 41,491 |
| Occupazione CPU del processo | % | 50,05 → 52,20 | 1.043× [1.016, 1.047] | 48,18 → 49,08 | 1.016× [1.004, 1.019] | 75,38 |
| RSS corrente a fine telemetria | MiB | 12,812 → 12,250 | 0.957× [0.946, 0.959] | 14,719 → 14,031 | 0.956× [0.950, 0.961] | 8,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 7,156 → 6,031 | 0.843× [0.843, 0.843] | 12,902 → 11,777 | 0.913× [0.913, 0.913] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 85,481 → 74,340 | 0.879× [0.850, 0.903] | 111,328 → 104,270 | 0.943× [0.878, 0.955] | 29,828 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 61,892 → 56,909 | 0.916× [0.912, 0.925] | 78,579 → 73,784 | 0.934× [0.931, 0.943] | 68,073 |
| Energia attribuita per riga logica del carico | nJ/riga | 6.189,19 → 5.690,92 | 0.916× [0.912, 0.925] | 7.857,91 → 7.378,38 | 0.934× [0.931, 0.943] | 6.807,34 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 472 → 435 | 0.924× [0.905, 0.926] | 594 → 549 | 0.929× [0.919, 0.936] | 221 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,812 → 12,250 | 0.957× [0.946, 0.959] | 14,719 → 14,031 | 0.956× [0.950, 0.961] | 8,812 |
| Intervallo wall della telemetria | ms | 83,717 → 81,131 | 0.959× [0.933, 0.991] | 115,894 → 112,951 | 0.967× [0.956, 1.040] | 63,516 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 86,230 → 79,415 | 0.903× [0.899, 0.946] | 84,198 → 79,573 | 0.908× [0.902, 0.956] | 32,340 |
| Commit | ms | 86,230 → 79,415 | 0.903× [0.899, 0.946] | 84,198 → 79,573 | 0.908× [0.902, 0.956] | 9,126 |
| Caricamento con tutte le fasi previste | ms | 378,948 → 371,016 | 0.979× [0.970, 1.055] | 540,295 → 538,326 | 0.996× [0.996, 0.996] | 356,293 |
| Righe, tutte le fasi previste | righe/s | 263.888,4 → 269.530,4 | 1.021× [0.948, 1.030] | 185.084,1 → 185.761,1 | 1.004× [1.004, 1.004] | 280.667,6 |
| Consolidamento | ms | — | — | 160,370 → 160,741 | 1.003× [0.995, 1.015] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 428.595,92 → 416.666,67 | 0.962× [0.927, 1.035] | 352.932,87 → 392.187,62 | 0.950× [0.948, 1.654] | 490,83 |
| Caricamento durevole | ms | 378,948 → 371,016 | 0.979× [0.970, 1.055] | 378,972 → 374,576 | 0.993× [0.988, 0.997] | 356,293 |
| Righe durevoli | righe/s | 263.888,4 → 269.530,4 | 1.021× [0.948, 1.030] | 263.871,6 → 266.968,7 | 1.007× [1.003, 1.012] | 280.667,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.848,15 → 52.863,62 | 1.040× [0.935, 1.077] | 53.429,08 → 52.747,62 | 0.952× [0.716, 1.064] | 53.167,73 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 163.047,02 → 162.818,72 | 0.981× [0.779, 1.165] | 208.689,85 → 229.021,62 | 1.097× [0.948, 1.307] | 185,37 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 168.776,37 → 190.171,92 | 1.127× [1.101, 1.307] | 196.394,20 → 198.341,86 | 1.010× [0.808, 1.244] | 50,80 |
| Caricamento SQL | ms | 292,036 → 291,276 | 0.991× [0.989, 1.101] | 289,546 → 293,874 | 1.015× [1.004, 1.022] | 323,954 |
| Righe caricate | righe/s | 342.423,4 → 343.316,5 | 1.009× [0.908, 1.012] | 345.368,8 → 340.282,2 | 0.985× [0.979, 0.996] | 308.686,0 |
| Apertura e DDL | ms | 24,247 → 21,516 | 0.868× [0.867, 1.155] | 24,154 → 24,328 | 0.996× [0.955, 1.007] | 9,785 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 254.803,04 → 262.591,25 | 1.031× [0.694, 1.348] | 229.874,49 → 252.092,37 | 1.074× [0.758, 1.214] | 45.593,40 |
| Riapertura | ms | 4,211 → 0,269 | 0.065× [0.063, 0.067] | 4,715 → 0,253 | 0.054× [0.051, 0.065] | 0,821 |
| Transazione con rollback | µs | 59,708 → 58,750 | 0.958× [0.945, 1.027] | 55,875 → 54,417 | 0.974× [0.903, 1.120] | 24,250 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.791,69 → 29.020,50 | 1.077× [1.075, 1.116] | 27.241,72 → 30.619,99 | 1.123× [1.049, 1.124] | 7.321,09 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,114 → 0,111 | 1.025× [0.952, 1.090] | 0,120 → 0,114 | 1.002× [0.952, 1.034] | 2,722 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.970× [0.912, 1.065] | 0,001 → 0,001 | 0.967× [0.714, 1.062] | 2,030 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000958 | 0.958× [0.958, 1.136] | 0,001 → 0,000958 | 0.958× [0.916, 1.130] | 1,951 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.925× [0.920, 1.085] | 0,006 → 0,005 | 0.883× [0.722, 1.141] | 2,213 |
| Equi-JOIN · prima chiamata | µs | 74,333 → 71,541 | 0.962× [0.946, 0.963] | 76,708 → 66,541 | 0.859× [0.796, 1.085] | 39,542 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,084 → 17,958 | 1.051× [1.002, 1.060] | 17,125 → 16,792 | 0.981× [0.915, 1.063] | 18,500 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,541 → 14,542 | 1.074× [1.063, 1.283] | 13,708 → 14,500 | 1.058× [0.985, 1.209] | 16,583 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,667 → 26,541 | 0.762× [0.750, 1.003] | 29,625 → 27,125 | 0.916× [0.874, 1.788] | 23,167 |
| SUM filtrata · prima chiamata | ms | 9,891 → 8,625 | 0.872× [0.866, 0.877] | 7,915 → 7,619 | 0.963× [0.916, 0.966] | 5,496 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.128× [0.848, 1.638] | 0,002 → 0,002 | 1.000× [0.975, 1.070] | 5,402 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.056× [0.972, 1.257] | 0,002 → 0,001 | 0.971× [0.945, 0.974] | 5,366 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,019 → 0,023 | 1.011× [0.917, 1.313] | 0,017 → 0,015 | 0.890× [0.702, 1.079] | 5,439 |
| GROUP BY COUNT · prima chiamata | ms | 9,810 → 8,387 | 0.857× [0.850, 0.860] | 7,660 → 7,444 | 0.974× [0.965, 0.988] | 20,192 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.903× [0.750, 1.000] | 0,004 → 0,003 | 0.798× [0.795, 1.758] | 19,712 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.923, 1.031] | 0,003 → 0,003 | 0.930× [0.897, 1.094] | 19,506 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,017 → 0,013 | 0.799× [0.613, 0.892] | 0,010 → 0,011 | 1.004× [0.810, 1.333] | 19,999 |
| Ricerca puntuale · prima chiamata | µs | 62,541 → 61,667 | 1.009× [0.879, 1.021] | 121,333 → 123,084 | 1.014× [0.986, 1.150] | 54 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 → 2,292 | 0.900× [0.860, 1.164] | 2,709 → 4,250 | 1.185× [0.831, 1.855] | 22,667 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,084 | 1.000× [0.924, 1.020] | 2,125 → 2,125 | 1.020× [1.000, 1.076] | 18,916 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,792 → 8,458 | 1.362× [0.768, 1.454] | 8,833 → 6,667 | 0.995× [0.721, 1.028] | 23,959 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 175 → 164,375 | 0.950× [0.867, 1.016] | 260,375 → 253,958 | 1.021× [0.943, 1.037] | 170,166 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,916 → 33,292 | 0.982× [0.932, 1.026] | 32,375 → 31,625 | 0.974× [0.917, 0.977] | 136,041 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,542 → 31,667 | 0.999× [0.993, 1.011] | 32 → 31,166 | 0.974× [0.969, 0.974] | 132,584 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 52,917 → 38,791 | 0.733× [0.687, 0.800] | 51,750 → 37,459 | 0.739× [0.724, 0.941] | 142,667 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 19,516 → 14,281 | 0.732× [0.732, 0.732] | 32,609 → 27,375 | 0.839× [0.839, 0.839] | 8,969 |
| Picco RSS, commit | MiB | 13,234 → 13,422 | 1.014× [1.011, 1.018] | 13,250 → 13,438 | 1.011× [1.008, 1.015] | 9,391 |
| Picco RSS, consolidamento | MiB | — | — | 14,109 → 14,234 | 1.009× [1.001, 1.010] | — |
| Picco RSS, caricamento sql | MiB | 7,500 → 7,672 | 1.023× [1.021, 1.025] | 7,500 → 7,688 | 1.025× [1.014, 1.025] | 9,391 |
| File principale | MiB | 19,516 → 14,281 | 0.732× [0.732, 0.732] | 32,609 → 27,375 | 0.839× [0.839, 0.839] | 8,969 |
| File principale per riga | B/riga | 204,64 → 149,75 | 0.732× [0.732, 0.732] | 341,93 → 287,05 | 0.839× [0.839, 0.839] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,516 → 6,562 | 1.007× [1.005, 1.007] | 6,531 → 6,562 | 1.007× [1.005, 1.007] | 6,594 |
| Picco RSS | MiB | 14,547 → 14,438 | 0.989× [0.989, 1.003] | 15,469 → 15,344 | 0.991× [0.989, 0.999] | 11,688 |
| Picco RSS, riapertura | MiB | 14,547 → 14,438 | 0.989× [0.989, 1.003] | 15,469 → 15,344 | 0.991× [0.989, 0.998] | 11,688 |
| Picco RSS, transazione con rollback | MiB | 14,516 → 14,422 | 0.990× [0.989, 1.003] | 15,453 → 15,328 | 0.992× [0.988, 0.999] | 11,688 |
| RSS corrente | MiB | 14,547 → 14,438 | 0.989× [0.989, 1.003] | 15,469 → 15,344 | 0.991× [0.989, 0.999] | 11,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,432 → 4,973 | 1.122× [1.122, 1.122] | 4,727 → 5,066 | 1.072× [1.072, 1.072] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,779 → 3,103 | 0.821× [0.821, 0.821] | 6,735 → 6,059 | 0.900× [0.900, 0.900] | 0,885 |
| Potenza media attribuita | W | 1,2204 → 1,2415 | 1.017× [0.987, 1.030] | 1,1591 → 1,1723 | 1.012× [1.011, 1.015] | 1,2861 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 62 → 66 | 1.065× [1.015, 1.177] | 146 → 154 | 1.034× [1.033, 1.055] | 32 |
| CPU totale per riga logica del carico | ns/riga | 3.838,55 → 3.741,29 | 0.968× [0.965, 1.053] | 5.166,04 → 5.122,69 | 0.997× [0.992, 0.998] | 5.178,82 |
| CPU di sistema | ms | 66,687 → 58,465 | 0.890× [0.876, 0.891] | 121,982 → 116,349 | 0.954× [0.938, 0.977] | 87,784 |
| CPU totale | ms | 383,855 → 374,129 | 0.968× [0.965, 1.053] | 516,604 → 512,269 | 0.997× [0.992, 0.998] | 517,882 |
| CPU utente | ms | 317,168 → 314,131 | 0.984× [0.983, 1.086] | 394,622 → 395,920 | 1.005× [1.003, 1.014] | 430,098 |
| Occupazione CPU del processo | % | 89,09 → 90,60 | 1.009× [0.998, 1.028] | 88,36 → 89,32 | 1.011× [1.002, 1.011] | 96,76 |
| RSS corrente a fine telemetria | MiB | 14,547 → 14,438 | 0.989× [0.989, 1.003] | 15,469 → 15,344 | 0.991× [0.989, 0.999] | 11,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 86,500 → 71,023 | 0.821× [0.821, 0.821] | 154,160 → 138,684 | 0.900× [0.900, 0.900] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 200,797 → 170,515 | 0.849× [0.802, 0.857] | 262,369 → 238,403 | 0.911× [0.909, 0.913] | 37,842 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 525,808 → 520,215 | 0.987× [0.983, 1.011] | 681,075 → 681,706 | 1.001× [0.998, 1.002] | 688,084 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.258,08 → 5.202,15 | 0.987× [0.983, 1.011] | 6.810,75 → 6.817,06 | 1.001× [0.998, 1.002] | 6.880,84 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 583 → 575 | 0.981× [0.981, 1.003] | 642 → 633 | 0.984× [0.981, 0.997] | 405 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,547 → 14,438 | 0.989× [0.989, 1.003] | 15,469 → 15,344 | 0.991× [0.989, 0.999] | 11,688 |
| Intervallo wall della telemetria | ms | 430,784 → 416,522 | 0.967× [0.959, 1.024] | 587,570 → 581,719 | 0.987× [0.985, 0.990] | 535,019 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 651,212 → 603,991 | 0.928× [0.889, 0.928] | 673,973 → 611,823 | 0.890× [0.889, 0.951] | 122,812 |
| Commit | ms | 651,212 → 603,991 | 0.928× [0.889, 0.928] | 673,973 → 611,823 | 0.890× [0.889, 0.951] | 9,751 |
| Caricamento con tutte le fasi previste | s | 3,537 → 3,472 | 0.982× [0.966, 0.997] | 4,995 → 4,905 | 0.980× [0.974, 1.024] | 3,381 |
| Righe, tutte le fasi previste | righe/s | 282.746,2 → 287.984,0 | 1.019× [1.003, 1.035] | 200.186,6 → 203.856,6 | 1.020× [0.977, 1.026] | 295.802,6 |
| Consolidamento | s | — | — | 1,433 → 1,443 | 1.020× [1.007, 1.121] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 431.629,83 → 404.040,40 | 0.902× [0.768, 0.965] | 353.982,30 → 526.260,39 | 1.467× [1.390, 1.691] | 40,70 |
| Caricamento durevole | s | 3,537 → 3,472 | 0.982× [0.966, 0.997] | 3,585 → 3,462 | 0.964× [0.961, 0.984] | 3,381 |
| Righe durevoli | righe/s | 282.746,2 → 287.984,0 | 1.019× [1.003, 1.035] | 278.906,8 → 288.818,7 | 1.037× [1.016, 1.040] | 295.802,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 44.526,77 → 54.298,84 | 1.192× [1.096, 1.307] | 53.144,56 → 52.840,16 | 0.994× [0.968, 1.009] | 53.239,63 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 109.892,53 → 117.530,91 | 1.070× [0.909, 1.316] | 95.085,96 → 113.525,42 | 1.193× [1.041, 1.276] | 16,48 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 126.984,13 → 102.130,44 | 0.804× [0.788, 0.918] | 100.162,26 → 106.951,87 | 1.068× [1.029, 1.118] | 4,70 |
| Caricamento SQL | s | 2,886 → 2,868 | 0.994× [0.984, 1.012] | 2,898 → 2,850 | 0.982× [0.978, 0.992] | 3,259 |
| Righe caricate | righe/s | 346.556,9 → 348.680,1 | 1.006× [0.988, 1.017] | 345.111,5 → 350.878,6 | 1.018× [1.008, 1.023] | 306.817,3 |
| Apertura e DDL | ms | 25,391 → 24,787 | 1.060× [0.595, 1.075] | 24,891 → 16,884 | 0.678× [0.479, 0.973] | 9,791 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 321.708,92 → 252.640,09 | 1.033× [0.732, 1.133] | 240.963,86 → 224.719,10 | 1.088× [0.933, 1.955] | 43.827,74 |
| Riapertura | ms | 6,020 → 0,349 | 0.061× [0.058, 0.071] | 3,892 → 0,401 | 0.103× [0.079, 0.140] | 0,998 |
| Transazione con rollback | µs | 62,958 → 60,834 | 1.004× [0.926, 1.017] | 65,125 → 62,541 | 0.945× [0.917, 1.015] | 24,666 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.310,02 → 29.593,15 | 1.086× [1.082, 1.086] | 27.235,34 → 30.326,00 | 1.106× [1.052, 1.129] | 7.214,14 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,130 → 0,117 | 0.998× [0.841, 1.056] | 0,120 → 0,113 | 0.974× [0.889, 0.991] | 25,020 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.000× [0.966, 1.000] | 0,001 → 0,001 | 0.871× [0.788, 0.871] | 24,564 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000958 | 0.923× [0.881, 0.958] | 0,001 → 0,000875 | 0.875× [0.760, 0.961] | 24,490 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.017× [0.975, 1.306] | 0,006 → 0,005 | 0.899× [0.695, 1.025] | 24,664 |
| Equi-JOIN · prima chiamata | µs | 74,584 → 70,625 | 0.947× [0.940, 0.968] | 75,833 → 71,583 | 0.944× [0.832, 0.989] | 38,750 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,833 → 16,458 | 0.956× [0.862, 1.089] | 16,250 → 16,833 | 1.119× [0.997, 1.135] | 18,458 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,459 → 13,708 | 1.012× [1.006, 1.031] | 13,250 → 14,125 | 1.057× [1.050, 1.163] | 15,791 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 48,250 → 26,667 | 0.624× [0.526, 0.716] | 31,375 → 28,375 | 0.904× [0.824, 0.941] | 21,875 |
| SUM filtrata · prima chiamata | ms | 96,127 → 84,158 | 0.874× [0.872, 0.893] | 75,535 → 71,834 | 0.951× [0.941, 0.974] | 59,915 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.977× [0.909, 1.049] | 0,002 → 0,002 | 0.935× [0.911, 0.935] | 60,733 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.973× [0.946, 1.055] | 0,002 → 0,002 | 1.027× [0.948, 1.081] | 60,087 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,032 → 0,036 | 1.118× [0.884, 1.344] | 0,044 → 0,036 | 0.817× [0.768, 0.950] | 61,006 |
| GROUP BY COUNT · prima chiamata | ms | 103,328 → 89,275 | 0.872× [0.859, 0.883] | 78,144 → 77,365 | 0.975× [0.975, 0.992] | 214,099 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.103× [0.986, 1.105] | 0,003 → 0,003 | 0.933× [0.807, 0.972] | 212,871 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.985× [0.954, 1.062] | 0,003 → 0,003 | 0.984× [0.868, 1.000] | 210,358 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,028 → 0,029 | 1.083× [1.053, 1.137] | 0,036 → 0,035 | 0.922× [0.875, 1.185] | 215,423 |
| Ricerca puntuale · prima chiamata | µs | 89,625 → 87,208 | 1.023× [0.964, 1.077] | 158,416 → 164,583 | 1.046× [1.036, 1.106] | 94,500 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,209 → 2,666 | 1.056× [1.016, 1.280] | 2,500 → 2,167 | 0.867× [0.295, 1.019] | 22,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2,125 | 1.042× [1.041, 1.062] | 2,125 → 2,041 | 0.902× [0.890, 1.064] | 18,625 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,541 → 6,583 | 0.898× [0.705, 1.218] | 7,833 → 13,458 | 0.806× [0.690, 1.718] | 28,666 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 189,292 → 170,292 | 0.917× [0.900, 0.934] | 346,417 → 357,333 | 1.011× [0.943, 1.061] | 177,625 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,500 → 32,208 | 0.995× [0.945, 1.008] | 32,792 → 31,708 | 0.978× [0.929, 0.991] | 137,250 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,292 → 31,750 | 1.009× [1.003, 1.021] | 31,833 → 31,208 | 0.988× [0.961, 0.993] | 135,542 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 51,167 → 37,792 | 0.743× [0.699, 0.759] | 51,959 → 37,667 | 0.740× [0.725, 0.932] | 144,250 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 208,109 → 144,109 | 0.692× [0.692, 0.692] | 336,109 → 288,109 | 0.857× [0.857, 0.857] | 96,062 |
| Picco RSS, commit | MiB | 13,453 → 13,469 | 1.001× [1.000, 1.013] | 13,375 → 13,516 | 1.008× [1.008, 1.012] | 9,562 |
| Picco RSS, consolidamento | MiB | — | — | 13,719 → 13,828 | 1.007× [1.005, 1.008] | — |
| Picco RSS, caricamento sql | MiB | 7,625 → 7,672 | 1.006× [1.004, 1.029] | 7,531 → 7,688 | 1.021× [1.021, 1.023] | 9,562 |
| File principale | MiB | 193,188 → 143,344 | 0.742× [0.742, 0.742] | 323,125 → 273,281 | 0.846× [0.846, 0.846] | 89,723 |
| File principale per riga | B/riga | 202,57 → 150,31 | 0.742× [0.742, 0.742] | 338,82 → 286,56 | 0.846× [0.846, 0.846] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,562 | 1.005× [1.005, 1.010] | 6,516 → 6,562 | 1.010× [1.005, 1.012] | 6,609 |
| Picco RSS | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,203 → 15,031 | 0.986× [0.983, 0.990] | 11,891 |
| Picco RSS, riapertura | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,188 → 15,031 | 0.987× [0.983, 0.990] | 11,891 |
| Picco RSS, transazione con rollback | MiB | 14,656 → 14,438 | 0.985× [0.981, 0.989] | 15,156 → 15,016 | 0.988× [0.983, 0.991] | 11,891 |
| RSS corrente | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,203 → 15,031 | 0.986× [0.983, 0.990] | 11,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,473 → 4,983 | 1.114× [1.114, 1.139] | 4,758 → 5,078 | 1.067× [1.057, 1.067] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 3,775 → 3,121 | 0.827× [0.827, 0.845] | 6,718 → 6,063 | 0.903× [0.894, 0.903] | 0,881 |
| Potenza media attribuita | W | 1,3485 → 1,3695 | 1.016× [1.006, 1.037] | 1,2799 → 1,2969 | 1.013× [0.987, 1.024] | 1,3010 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 157 → 195 | 0.965× [0.707, 3.271] | 890 → 1.095 | 1.230× [0.954, 3.179] | 200 |
| CPU totale per riga logica del carico | ns/riga | 3.713,62 → 3.633,93 | 0.979× [0.965, 0.986] | 5.056,43 → 4.988,94 | 0.983× [0.975, 1.006] | 5.173,38 |
| CPU di sistema | s | 0,584 → 0,527 | 0.901× [0.864, 0.972] | 1,146 → 1,095 | 0.959× [0.940, 1.047] | 0,782 |
| CPU totale | s | 3,714 → 3,634 | 0.979× [0.965, 0.986] | 5,056 → 4,989 | 0.983× [0.975, 1.006] | 5,173 |
| CPU utente | s | 3,144 → 3,107 | 0.988× [0.984, 0.993] | 3,910 → 3,890 | 0.994× [0.979, 0.995] | 4,378 |
| Occupazione CPU del processo | % | 98,04 → 98,20 | 1.004× [0.999, 1.004] | 97,39 → 97,50 | 1.003× [0.987, 1.004] | 99,28 |
| RSS corrente a fine telemetria | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,203 → 15,031 | 0.986× [0.983, 0.990] | 11,734 |
| Byte letti attribuiti dal sistema | KiB | 8 → 4 | 0.019× [0.000, 21.500] | 188 → 72 | 0.375× [0.000, 72.340] | 0 |
| Velocità di lettura attribuita | KiB/s | 2,115 → 1,088 | 0.020× [0.000, 21.794] | 36,217 → 14,130 | 0.383× [0.000, 70.981] | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,844 → 0,698 | 0.827× [0.827, 0.845] | 1,501 → 1,355 | 0.903× [0.894, 0.903] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 225,945 → 193,032 | 0.857× [0.848, 0.860] | 295,441 → 272,317 | 0.922× [0.877, 0.929] | 38,716 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,109 → 5,071 | 0.992× [0.990, 0.997] | 6,660 → 6,627 | 0.995× [0.992, 1.005] | 6,778 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.109,44 → 5.071,08 | 0.992× [0.990, 0.997] | 6.660,18 → 6.626,76 | 0.995× [0.992, 1.005] | 6.778,44 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 591 → 576 | 0.975× [0.973, 0.981] | 625 → 613 | 0.976× [0.971, 0.982] | 420 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,672 → 14,453 | 0.985× [0.984, 0.989] | 15,203 → 15,031 | 0.986× [0.983, 0.990] | 11,891 |
| Intervallo wall della telemetria | s | 3,796 → 3,701 | 0.975× [0.961, 0.986] | 5,204 → 5,096 | 0.979× [0.972, 1.019] | 5,210 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 58,40 → 58,96 | 1.013× [1.005, 1.023] | 59,83 → 59,72 | 0.997× [0.992, 0.998] | 77,00 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 464,16 → 453,22 | 0.997× [0.867, 1.031] | 473,17 → 458,12 | 0.968× [0.898, 1.088] | 42.906,96 |
| DELETE batch · frequenza di servizio | op/s | 52,27 → 52,49 | 1.015× [0.990, 1.020] | 53,11 → 52,66 | 0.995× [0.986, 1.003] | 76,85 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 58,32 → 58,12 | 0.998× [0.992, 1.024] | 58,55 → 58,82 | 1.004× [0.997, 1.005] | 77,56 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 583,10 → 591,19 | 1.025× [0.917, 1.075] | 564,42 → 574,57 | 1.010× [0.980, 1.018] | 14.076,32 |
| INSERT batch · frequenza di servizio | op/s | 53,26 → 53,18 | 1.004× [0.985, 1.025] | 53,05 → 53,36 | 1.004× [0.995, 1.006] | 77,13 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 58,64 → 58,34 | 0.995× [0.983, 1.021] | 58,35 → 58,54 | 1.003× [1.003, 1.007] | 75,29 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 442,22 → 432,29 | 0.978× [0.803, 1.032] | 430,51 → 437,35 | 1.016× [0.965, 1.021] | 22.529,05 |
| UPDATE batch · frequenza di servizio | op/s | 51,76 → 51,73 | 1.000× [0.961, 1.016] | 51,45 → 51,70 | 1.004× [0.999, 1.009] | 75,03 |
| Consolidamento | ms | 0 → 0 | — | 17,070 → 17,955 | 0.997× [0.945, 1.117] | 0 |
| Commit in preparazione | ms | 17,273 → 15,915 | 0.925× [0.643, 1.114] | 15,176 → 15,310 | 1.075× [0.831, 1.193] | 8,565 |
| Caricamento in preparazione | ms | 0,973 → 1,156 | 1.188× [0.777, 1.355] | 0,984 → 0,950 | 0.973× [0.966, 1.039] | 0,521 |
| Preparazione | ms | 43,773 → 41,864 | 0.984× [0.840, 0.996] | 58,801 → 60,949 | 1.066× [0.948, 1.079] | 19,671 |
| Apertura e schema in preparazione | ms | 25,527 → 24,795 | 1.037× [0.905, 1.042] | 25,600 → 26,183 | 1.030× [0.990, 1.102] | 9,252 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,03 → 62,74 | 1.019× [0.963, 1.030] | 62,23 → 61,48 | 0.988× [0.969, 1.023] | 77,05 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 483,83 → 472,99 | 0.993× [0.797, 1.027] | 469,46 → 476,74 | 1.010× [0.990, 1.053] | 72.241,44 |
| DELETE singolo · frequenza di servizio | op/s | 54,19 → 55,29 | 1.020× [0.944, 1.025] | 54,95 → 54,42 | 0.990× [0.978, 1.019] | 76,95 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 60,76 → 61,83 | 1.018× [0.968, 1.032] | 61,26 → 61,28 | 0.998× [0.973, 1.010] | 77,32 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 572,66 → 554,41 | 0.994× [0.822, 1.010] | 544,00 → 545,99 | 1.013× [0.979, 1.048] | 50.217,52 |
| INSERT singolo · frequenza di servizio | op/s | 54,66 → 55,63 | 1.015× [0.954, 1.030] | 55,05 → 55,10 | 1.000× [0.973, 1.013] | 77,19 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 62,85 → 62,29 | 0.984× [0.960, 1.002] | 62,84 → 62,84 | 0.995× [0.993, 1.005] | 74,16 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 570,05 → 544,22 | 0.955× [0.791, 1.084] | 560,05 → 549,86 | 0.986× [0.935, 1.015] | 41.219,45 |
| UPDATE singolo · frequenza di servizio | op/s | 56,48 → 55,89 | 0.993× [0.942, 0.997] | 56,76 → 56,50 | 0.997× [0.987, 1.003] | 74,02 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 18,893 → 18,800 | 0.985× [0.960, 1.006] | 18,814 → 18,761 | 0.996× [0.994, 1.005] | 10,994 |
| DELETE batch · P95 | ms | 21,612 → 21,522 | 0.961× [0.960, 0.996] | 21,497 → 21,511 | 1.000× [0.999, 1.003] | 15,967 |
| DELETE batch · P99 | ms | 22,636 → 22,762 | 0.989× [0.919, 1.052] | 24,694 → 22,530 | 0.945× [0.912, 0.997] | 17,066 |
| DELETE batch · minimo dei campioni | ms | 15,438 → 14,857 | 1.012× [0.940, 1.064] | 14,826 → 14,604 | 0.986× [0.937, 1.078] | 9,822 |
| DELETE batch · massimo dei campioni | ms | 25,660 → 23,876 | 0.965× [0.871, 1.054] | 25,755 → 24,541 | 0.954× [0.952, 0.991] | 22,978 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 16,824 → 17,068 | 0.987× [0.971, 1.029] | 16,773 → 16,714 | 1.006× [0.997, 1.012] | 10,969 |
| DELETE batch, commit e checkpoint · P95 | ms | 18,717 → 18,776 | 0.975× [0.916, 1.004] | 18,638 → 18,488 | 0.994× [0.992, 1.002] | 15,941 |
| DELETE batch, commit e checkpoint · P99 | ms | 19,786 → 20,697 | 0.975× [0.884, 1.117] | 23,221 → 20,504 | 0.888× [0.883, 0.995] | 17,044 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 12,944 → 13,302 | 1.028× [0.997, 1.077] | 13,283 → 12,821 | 0.965× [0.937, 1.144] | 9,800 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 22,422 → 22,363 | 1.005× [0.907, 1.105] | 24,138 → 22,226 | 0.952× [0.886, 0.963] | 22,957 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 2,310 → 2,278 | 0.977× [0.760, 1.517] | 2,122 → 2,215 | 1.044× [0.855, 1.279] | 0,024 |
| DELETE batch, esecuzione · P95 | ms | 2,957 → 3,012 | 1.016× [1.001, 1.026] | 2,925 → 2,977 | 1.018× [0.984, 1.022] | 0,029 |
| DELETE batch, esecuzione · P99 | ms | 3,020 → 3,081 | 1.022× [1.020, 1.024] | 3,032 → 3,080 | 1.004× [0.989, 1.052] | 0,031 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,195 → 1,263 | 1.056× [1.039, 1.209] | 1,239 → 1,214 | 1.011× [0.871, 1.136] | 0,013 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,184 → 3,098 | 0.982× [0.971, 1.004] | 3,069 → 3,082 | 1.013× [0.975, 1.034] | 0,033 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 18,866 → 18,818 | 0.997× [0.956, 1.006] | 18,876 → 18,824 | 0.998× [0.997, 0.999] | 11,024 |
| INSERT batch · P95 | ms | 20,838 → 20,851 | 1.000× [0.994, 1.008] | 20,835 → 20,852 | 1.001× [0.958, 1.005] | 15,979 |
| INSERT batch · P99 | ms | 21,822 → 22,998 | 1.000× [0.975, 1.233] | 20,881 → 22,598 | 1.081× [0.997, 1.192] | 17,576 |
| INSERT batch · minimo dei campioni | ms | 14,692 → 14,987 | 1.012× [1.005, 1.200] | 13,921 → 13,600 | 1.012× [0.977, 1.063] | 10,048 |
| INSERT batch · massimo dei campioni | ms | 23,967 → 25,902 | 1.118× [0.862, 1.231] | 24,460 → 24,908 | 1.139× [0.859, 1.221] | 22,908 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 17,351 → 17,033 | 0.975× [0.957, 1.019] | 17,241 → 16,885 | 0.996× [0.979, 0.997] | 10,955 |
| INSERT batch, commit e checkpoint · P95 | ms | 18,602 → 18,605 | 0.998× [0.993, 1.040] | 18,595 → 18,597 | 1.000× [0.972, 1.003] | 15,899 |
| INSERT batch, commit e checkpoint · P99 | ms | 20,122 → 20,742 | 0.978× [0.930, 1.314] | 18,733 → 19,480 | 1.040× [0.994, 1.230] | 17,491 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 12,523 → 13,779 | 1.069× [0.993, 1.218] | 12,904 → 12,098 | 1.022× [0.938, 1.048] | 9,987 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 22,604 → 24,547 | 1.086× [0.896, 1.320] | 23,460 → 23,871 | 1.219× [0.795, 1.271] | 22,860 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,684 → 1,530 | 0.873× [0.773, 1.309] | 1,957 → 1,806 | 0.931× [0.907, 1.019] | 0,072 |
| INSERT batch, esecuzione · P95 | ms | 2,374 → 2,347 | 1.008× [0.980, 1.011] | 2,352 → 2,360 | 1.016× [0.995, 1.042] | 0,081 |
| INSERT batch, esecuzione · P99 | ms | 2,435 → 2,408 | 0.992× [0.969, 1.017] | 2,412 → 2,435 | 1.010× [0.987, 1.833] | 0,085 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 1,004 → 1,011 | 1.045× [1.007, 1.317] | 0,999 → 1,003 | 1.077× [0.833, 1.267] | 0,042 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,502 → 2,566 | 1.000× [0.991, 1.033] | 2,521 → 2,506 | 0.975× [0.686, 2.407] | 0,087 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 19,332 → 19,369 | 1.002× [0.996, 1.046] | 19,422 → 19,432 | 1.000× [0.998, 1.001] | 11,944 |
| UPDATE batch · P95 | ms | 21,430 → 21,396 | 0.999× [0.994, 1.004] | 21,459 → 21,428 | 0.999× [0.994, 1.000] | 15,986 |
| UPDATE batch · P99 | ms | 24,576 → 22,107 | 0.903× [0.869, 1.030] | 22,062 → 24,233 | 1.080× [0.981, 1.210] | 16,924 |
| UPDATE batch · minimo dei campioni | ms | 15,572 → 15,864 | 1.063× [0.942, 1.243] | 15,493 → 14,283 | 0.951× [0.914, 1.114] | 10,862 |
| UPDATE batch · massimo dei campioni | ms | 26,409 → 23,300 | 0.902× [0.850, 1.078] | 26,316 → 27,282 | 1.041× [0.999, 1.111] | 16,956 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 17,165 → 17,268 | 1.006× [0.973, 1.010] | 17,203 → 17,153 | 0.998× [0.997, 0.999] | 11,901 |
| UPDATE batch, commit e checkpoint · P95 | ms | 18,598 → 18,606 | 1.000× [0.997, 1.000] | 18,724 → 18,652 | 0.996× [0.988, 1.026] | 15,934 |
| UPDATE batch, commit e checkpoint · P99 | ms | 22,799 → 19,217 | 0.834× [0.826, 1.027] | 19,410 → 21,307 | 1.094× [0.910, 1.306] | 16,872 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,060 → 14,549 | 1.149× [0.952, 1.257] | 13,340 → 12,118 | 1.007× [0.853, 1.050] | 10,798 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 24,549 → 20,969 | 0.941× [0.787, 1.039] | 23,510 → 24,572 | 1.045× [0.999, 1.108] | 16,904 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 2,284 → 2,513 | 1.069× [1.040, 1.668] | 2,630 → 2,360 | 0.925× [0.897, 1.054] | 0,044 |
| UPDATE batch, esecuzione · P95 | ms | 2,868 → 2,907 | 1.013× [1.005, 1.048] | 2,886 → 2,905 | 1.006× [0.999, 1.034] | 0,055 |
| UPDATE batch, esecuzione · P99 | ms | 2,897 → 2,975 | 1.018× [0.982, 1.058] | 2,934 → 3,002 | 1.021× [1.002, 1.030] | 0,062 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 1,154 → 1,209 | 1.048× [1.028, 1.192] | 1,199 → 1,198 | 1.018× [0.917, 1.186] | 0,025 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,902 → 3,170 | 1.065× [1.026, 1.097] | 2,958 → 3,047 | 1.009× [0.647, 1.030] | 0,076 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 18,666 → 17,905 | 0.960× [0.959, 1.061] | 18,448 → 18,597 | 1.008× [0.963, 1.044] | 11,029 |
| DELETE singolo · P95 | ms | 19,841 → 19,832 | 0.999× [0.998, 1.053] | 19,841 → 19,848 | 1.000× [0.999, 1.006] | 16,016 |
| DELETE singolo · P99 | ms | 19,904 → 19,948 | 1.008× [0.998, 1.052] | 20,814 → 21,848 | 1.050× [0.986, 1.146] | 16,946 |
| DELETE singolo · minimo dei campioni | ms | 14,891 → 14,862 | 0.998× [0.805, 1.022] | 13,565 → 14,817 | 1.101× [0.937, 1.150] | 9,904 |
| DELETE singolo · massimo dei campioni | ms | 25,013 → 20,812 | 1.052× [0.799, 1.068] | 25,844 → 23,778 | 0.920× [0.837, 1.082] | 17,993 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,383 → 16,184 | 0.991× [0.988, 1.039] | 16,273 → 16,320 | 1.003× [0.996, 1.017] | 11,014 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,434 → 17,373 | 0.998× [0.993, 1.051] | 17,415 → 17,397 | 0.998× [0.996, 1.046] | 15,999 |
| DELETE singolo, commit e checkpoint · P99 | ms | 18,259 → 18,258 | 1.041× [0.953, 1.065] | 19,141 → 20,776 | 1.085× [0.917, 1.147] | 16,927 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 13,550 → 13,030 | 0.962× [0.796, 0.984] | 11,771 → 13,445 | 1.142× [0.969, 1.188] | 9,897 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 23,707 → 18,829 | 1.016× [0.793, 1.017] | 23,430 → 22,478 | 0.959× [0.824, 1.089] | 17,979 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 2,384 → 2,406 | 1.015× [0.958, 1.800] | 2,393 → 2,316 | 0.964× [0.962, 0.968] | 0,014 |
| DELETE singolo, esecuzione · P95 | ms | 2,573 → 2,609 | 1.013× [0.998, 1.014] | 2,569 → 2,589 | 1.008× [1.006, 1.016] | 0,018 |
| DELETE singolo, esecuzione · P99 | ms | 2,655 → 2,659 | 1.002× [0.997, 1.013] | 2,620 → 2,670 | 1.019× [1.014, 1.049] | 0,019 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 1,056 → 1,097 | 1.026× [1.014, 1.234] | 1,071 → 1,086 | 0.979× [0.846, 1.247] | 0,007 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,709 → 2,675 | 1.000× [0.988, 1.020] | 2,640 → 2,693 | 1.016× [1.013, 1.063] | 0,020 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 18,564 → 17,818 | 0.960× [0.952, 1.058] | 17,916 → 17,893 | 0.991× [0.984, 1.046] | 11,073 |
| INSERT singolo · P95 | ms | 19,672 → 19,651 | 1.006× [0.998, 1.048] | 19,665 → 19,670 | 1.000× [1.000, 1.002] | 15,968 |
| INSERT singolo · P99 | ms | 21,470 → 21,642 | 1.007× [0.997, 1.104] | 21,745 → 20,854 | 1.016× [0.845, 1.046] | 16,633 |
| INSERT singolo · minimo dei campioni | ms | 14,703 → 14,801 | 1.007× [0.996, 1.076] | 13,973 → 14,542 | 1.006× [0.974, 1.062] | 9,837 |
| INSERT singolo · massimo dei campioni | ms | 23,573 → 24,723 | 1.089× [0.954, 1.196] | 22,635 → 24,879 | 1.159× [0.917, 1.253] | 16,952 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,529 → 16,295 | 0.979× [0.956, 1.042] | 16,440 → 16,394 | 0.994× [0.986, 1.047] | 11,054 |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,478 → 17,490 | 1.021× [0.996, 1.034] | 17,489 → 17,508 | 1.001× [0.997, 1.002] | 15,947 |
| INSERT singolo, commit e checkpoint · P99 | ms | 19,146 → 19,442 | 1.000× [0.994, 1.117] | 19,656 → 19,525 | 1.009× [0.866, 1.048] | 16,603 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 12,641 → 13,471 | 1.075× [0.984, 1.078] | 12,543 → 13,300 | 1.005× [1.005, 1.085] | 9,814 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 22,454 → 23,482 | 1.046× [0.895, 1.237] | 20,650 → 23,732 | 1.161× [0.908, 1.290] | 16,932 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,933 → 1,998 | 1.034× [0.968, 1.676] | 2,076 → 1,995 | 0.985× [0.952, 1.006] | 0,020 |
| INSERT singolo, esecuzione · P95 | ms | 2,287 → 2,322 | 1.028× [1.014, 1.041] | 2,274 → 2,324 | 1.008× [0.996, 1.054] | 0,024 |
| INSERT singolo, esecuzione · P99 | ms | 2,340 → 2,454 | 1.039× [1.018, 1.065] | 2,320 → 2,400 | 1.020× [1.005, 1.044] | 0,026 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 0,962 → 1,009 | 1.048× [1.031, 1.370] | 0,950 → 0,958 | 1.049× [0.848, 1.167] | 0,009 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,392 → 2,478 | 1.028× [1.028, 1.068] | 2,478 → 2,455 | 1.021× [0.962, 1.021] | 0,028 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 17,643 → 17,702 | 1.016× [1.003, 1.053] | 17,696 → 17,679 | 0.999× [0.994, 1.004] | 11,960 |
| UPDATE singolo · P95 | ms | 19,410 → 19,441 | 1.008× [1.001, 1.038] | 19,394 → 19,402 | 1.000× [0.998, 1.003] | 16,031 |
| UPDATE singolo · P99 | ms | 22,779 → 20,574 | 0.858× [0.841, 1.009] | 20,471 → 20,226 | 0.988× [0.916, 1.121] | 18,071 |
| UPDATE singolo · minimo dei campioni | ms | 12,933 → 14,701 | 1.075× [1.002, 1.237] | 13,737 → 14,534 | 1.061× [0.935, 1.080] | 10,815 |
| UPDATE singolo · massimo dei campioni | ms | 23,734 → 22,760 | 0.949× [0.832, 0.994] | 24,787 → 21,321 | 1.030× [0.731, 1.032] | 21,969 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 15,843 → 16,108 | 1.033× [0.985, 1.039] | 15,957 → 15,980 | 0.998× [0.995, 1.016] | 11,938 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,079 → 17,176 | 1.009× [1.004, 1.012] | 17,084 → 17,044 | 0.998× [0.974, 1.002] | 16,004 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 21,546 → 17,600 | 0.843× [0.814, 0.952] | 18,832 → 17,887 | 0.937× [0.917, 1.138] | 18,049 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 11,665 → 13,387 | 1.148× [0.987, 1.219] | 12,584 → 13,233 | 1.074× [0.937, 1.164] | 10,781 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 21,824 → 21,517 | 0.954× [0.830, 0.995] | 23,458 → 18,952 | 0.975× [0.721, 0.989] | 21,946 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,516 → 1,901 | 1.254× [0.771, 1.599] | 1,799 → 1,824 | 1.026× [0.973, 1.265] | 0,024 |
| UPDATE singolo, esecuzione · P95 | ms | 2,471 → 2,486 | 1.005× [0.999, 1.016] | 2,467 → 2,504 | 1.023× [1.003, 1.032] | 0,033 |
| UPDATE singolo, esecuzione · P99 | ms | 2,524 → 2,549 | 1.010× [0.973, 1.053] | 2,494 → 2,568 | 1.032× [1.008, 1.037] | 0,036 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 164,042 → 178,792 | 1.090× [0.690, 1.493] | 247,167 → 252,167 | 1.006× [0.993, 1.061] | 11,500 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,549 → 2,650 | 1.040× [0.958, 1.748] | 2,511 → 2,649 | 1.064× [1.013, 2.177] | 0,039 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,156 → 96,359 | 1.002× [0.998, 1.003] | 96,438 → 96,562 | 1.000× [0.999, 1.001] | 0,020 |
| File principale | MiB | 94,078 → 94,078 | 1.000× [1.000, 1.000] | 94,594 → 94,594 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,639 → 2,639 | 1.000× [1.000, 1.000] | 2,630 → 2,630 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0337 → 0,0333 | 1.026× [0.721, 1.110] | 0,0324 → 0,0339 | 1.027× [0.949, 1.094] | 0,0047 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 11.887 → 11.865 | 1.012× [0.988, 1.012] | 11.937 → 11.947 | 1.001× [0.992, 1.009] | 9.042 |
| CPU di sistema | s | 1,383 → 1,375 | 0.994× [0.972, 1.096] | 1,382 → 1,390 | 1.006× [0.978, 1.023] | 0,353 |
| CPU totale | s | 2,397 → 2,421 | 1.002× [0.968, 1.143] | 2,407 → 2,422 | 1.010× [0.971, 1.027] | 0,421 |
| CPU utente | s | 1,011 → 1,042 | 1.011× [0.963, 1.212] | 1,024 → 1,031 | 1.015× [0.963, 1.034] | 0,068 |
| Occupazione CPU del processo | % | 21,03 → 21,38 | 1.020× [0.976, 1.098] | 21,42 → 21,45 | 1.005× [0.968, 1.028] | 5,32 |
| RSS corrente a fine telemetria | MiB | 9,703 → 9,547 | 0.990× [0.982, 0.997] | 9,906 → 10,062 | 1.000× [0.992, 1.017] | 7,219 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 248,270 → 248,301 | 1.000× [1.000, 1.000] | 248,809 → 248,777 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 21,805 → 21,963 | 1.008× [0.961, 1.018] | 22,024 → 22,033 | 0.997× [0.996, 1.000] | 1,485 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 383,514 → 378,626 | 1.008× [0.750, 1.101] | 367,489 → 382,322 | 1.032× [0.948, 1.098] | 37,051 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 137 → 125 | 0.935× [0.912, 0.947] | 102 → 133 | 0.937× [0.909, 1.304] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,703 → 9,547 | 0.990× [0.982, 0.997] | 9,906 → 10,062 | 1.000× [0.992, 1.017] | 7,219 |
| Intervallo wall della telemetria | s | 11,386 → 11,304 | 0.992× [0.982, 1.040] | 11,297 → 11,291 | 1.003× [0.999, 1.004] | 7,902 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 48,05 → 49,64 | 0.996× [0.991, 1.043] | 48,90 → 49,39 | 1.000× [0.998, 1.023] | 79,07 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 142,96 → 146,84 | 1.027× [0.981, 1.039] | 141,81 → 145,53 | 1.034× [0.992, 1.037] | 41.837,59 |
| DELETE batch · frequenza di servizio | op/s | 36,21 → 37,10 | 1.000× [0.993, 1.042] | 36,29 → 36,69 | 1.008× [1.008, 1.015] | 78,90 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 48,33 → 49,01 | 1.016× [1.004, 1.032] | 48,73 → 48,85 | 0.991× [0.975, 1.035] | 79,62 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 240,95 → 242,54 | 1.015× [0.986, 1.025] | 235,12 → 242,46 | 1.031× [1.021, 1.090] | 14.458,27 |
| INSERT batch · frequenza di servizio | op/s | 40,21 → 40,83 | 1.016× [1.001, 1.031] | 40,31 → 40,62 | 1.008× [0.984, 1.033] | 79,16 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 48,68 → 49,73 | 1.022× [0.986, 1.022] | 48,22 → 49,22 | 1.021× [0.956, 1.066] | 76,34 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 143,48 → 145,46 | 1.020× [0.974, 1.021] | 144,02 → 146,41 | 1.020× [0.981, 1.040] | 21.860,89 |
| UPDATE batch · frequenza di servizio | op/s | 36,44 → 37,06 | 1.021× [0.983, 1.022] | 36,13 → 36,86 | 1.020× [0.976, 1.044] | 76,06 |
| Consolidamento | ms | 0 → 0 | — | 24,027 → 23,992 | 0.999× [0.880, 1.038] | 0 |
| Commit in preparazione | ms | 19,876 → 20,358 | 1.081× [0.958, 1.119] | 20,367 → 18,454 | 0.994× [0.906, 1.052] | 12,070 |
| Caricamento in preparazione | ms | 3,380 → 2,909 | 0.857× [0.702, 1.138] | 2,892 → 2,843 | 0.980× [0.978, 1.027] | 4,691 |
| Preparazione | ms | 48,186 → 49,349 | 0.995× [0.959, 1.088] | 73,462 → 70,573 | 0.972× [0.958, 0.977] | 26,524 |
| Apertura e schema in preparazione | ms | 24,261 → 25,495 | 1.077× [0.863, 1.087] | 26,158 → 24,376 | 0.956× [0.895, 1.011] | 10,273 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,53 → 60,51 | 0.983× [0.983, 0.991] | 61,02 → 61,34 | 1.001× [0.959, 1.005] | 80,93 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 185,70 → 193,42 | 1.042× [1.003, 1.050] | 184,92 → 190,78 | 1.036× [1.024, 1.064] | 69.787,57 |
| DELETE singolo · frequenza di servizio | op/s | 46,22 → 46,09 | 0.997× [0.988, 1.005] | 45,52 → 46,42 | 1.006× [0.978, 1.020] | 80,82 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 60,50 → 59,56 | 0.984× [0.968, 1.010] | 59,18 → 60,14 | 1.019× [1.001, 1.023] | 79,61 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 244,87 → 248,17 | 1.016× [0.978, 1.032] | 245,36 → 246,64 | 1.009× [1.003, 1.011] | 54.194,52 |
| INSERT singolo · frequenza di servizio | op/s | 48,48 → 48,03 | 0.991× [0.981, 1.004] | 47,61 → 48,35 | 1.016× [1.003, 1.020] | 79,49 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 61,34 → 61,84 | 1.004× [0.998, 1.057] | 60,65 → 63,63 | 1.012× [0.994, 1.061] | 78,39 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 205,06 → 206,30 | 1.009× [1.006, 1.023] | 200,19 → 206,75 | 1.033× [0.996, 1.039] | 34.359,42 |
| UPDATE singolo · frequenza di servizio | op/s | 47,28 → 47,56 | 1.005× [1.004, 1.045] | 46,65 → 48,66 | 1.009× [1.003, 1.056] | 78,20 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 27,330 → 27,254 | 1.018× [0.977, 1.033] | 27,341 → 27,263 | 0.997× [0.994, 0.998] | 11,956 |
| DELETE batch · P95 | ms | 29,311 → 28,304 | 0.991× [0.963, 1.000] | 29,205 → 28,288 | 0.972× [0.965, 0.997] | 15,915 |
| DELETE batch · minimo dei campioni | ms | 24,570 → 25,329 | 1.040× [1.031, 1.144] | 25,436 → 25,262 | 0.983× [0.966, 1.127] | 10,937 |
| DELETE batch · massimo dei campioni | ms | 35,348 → 29,264 | 0.830× [0.784, 0.965] | 29,318 → 29,220 | 0.997× [0.903, 1.063] | 15,930 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 20,602 → 20,414 | 1.028× [0.981, 1.033] | 20,301 → 20,364 | 1.003× [0.988, 1.013] | 11,925 |
| DELETE batch, commit e checkpoint · P95 | ms | 22,400 → 21,568 | 0.966× [0.960, 1.006] | 22,022 → 21,528 | 0.982× [0.972, 1.001] | 15,889 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 17,111 → 18,622 | 1.076× [1.046, 1.243] | 18,589 → 18,390 | 0.983× [0.953, 1.215] | 10,916 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 28,531 → 22,188 | 0.783× [0.741, 0.940] | 22,507 → 22,255 | 0.989× [0.889, 1.083] | 15,906 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 6,897 → 6,797 | 0.986× [0.968, 1.016] | 7,052 → 6,888 | 0.975× [0.956, 0.999] | 0,024 |
| DELETE batch, esecuzione · P95 | ms | 7,209 → 6,989 | 0.969× [0.928, 1.074] | 7,278 → 7,194 | 0.974× [0.959, 1.031] | 0,028 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 6,811 → 6,699 | 0.981× [0.975, 1.004] | 6,804 → 6,660 | 0.979× [0.973, 1.008] | 0,010 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,459 → 6,997 | 0.926× [0.885, 1.062] | 7,320 → 7,199 | 0.973× [0.945, 1.029] | 0,031 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 24,946 → 24,462 | 0.980× [0.962, 1.000] | 24,927 → 24,520 | 0.987× [0.982, 1.000] | 11,943 |
| INSERT batch · P95 | ms | 25,955 → 25,967 | 1.001× [0.960, 1.032] | 25,955 → 25,968 | 0.996× [0.945, 1.001] | 14,924 |
| INSERT batch · minimo dei campioni | ms | 22,938 → 22,727 | 0.991× [0.912, 1.002] | 22,893 → 21,850 | 0.954× [0.914, 0.954] | 11,888 |
| INSERT batch · massimo dei campioni | ms | 27,264 → 25,969 | 0.953× [0.893, 1.045] | 25,957 → 30,964 | 1.072× [0.999, 1.195] | 18,825 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 20,783 → 20,368 | 0.977× [0.957, 1.000] | 20,672 → 20,329 | 0.995× [0.983, 1.007] | 11,873 |
| INSERT batch, commit e checkpoint · P95 | ms | 21,864 → 21,851 | 0.999× [0.982, 1.039] | 21,687 → 21,922 | 1.013× [0.997, 1.018] | 14,836 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 18,872 → 18,413 | 0.976× [0.896, 1.000] | 17,808 → 17,507 | 0.946× [0.896, 1.044] | 11,812 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 23,052 → 21,870 | 0.949× [0.889, 1.052] | 21,814 → 26,395 | 1.096× [1.005, 1.211] | 18,767 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 4,119 → 4,119 | 1.001× [0.992, 1.005] | 4,164 → 4,066 | 0.974× [0.965, 0.997] | 0,073 |
| INSERT batch, esecuzione · P95 | ms | 4,421 → 4,205 | 0.945× [0.935, 1.068] | 4,462 → 4,344 | 0.974× [0.921, 1.004] | 0,082 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 4,038 → 4,000 | 1.003× [0.987, 1.007] | 4,048 → 3,961 | 0.970× [0.969, 1.000] | 0,024 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,588 → 4,313 | 0.942× [0.740, 1.113] | 4,619 → 4,436 | 0.997× [0.410, 1.010] | 0,085 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 27,517 → 27,041 | 0.982× [0.967, 1.012] | 27,427 → 27,415 | 1.000× [0.954, 1.007] | 11,979 |
| UPDATE batch · P95 | ms | 28,611 → 28,479 | 0.993× [0.968, 1.018] | 28,736 → 28,494 | 0.990× [0.967, 1.010] | 16,882 |
| UPDATE batch · minimo dei campioni | ms | 25,570 → 25,455 | 1.003× [0.995, 1.034] | 25,538 → 25,301 | 0.974× [0.883, 0.991] | 11,085 |
| UPDATE batch · massimo dei campioni | ms | 29,954 → 28,525 | 0.951× [0.933, 1.033] | 30,505 → 28,508 | 0.935× [0.805, 1.217] | 19,055 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 20,568 → 20,122 | 0.978× [0.961, 0.998] | 20,492 → 20,627 | 1.007× [0.934, 1.021] | 11,936 |
| UPDATE batch, commit e checkpoint · P95 | ms | 21,749 → 21,628 | 0.995× [0.959, 0.997] | 21,709 → 21,638 | 0.997× [0.961, 1.024] | 16,825 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 18,392 → 18,480 | 1.005× [0.994, 1.037] | 18,528 → 18,214 | 0.989× [0.824, 1.010] | 11,045 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 21,900 → 21,696 | 0.989× [0.916, 0.994] | 23,612 → 21,650 | 0.916× [0.759, 1.280] | 19,000 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 6,904 → 6,838 | 0.985× [0.983, 1.018] | 6,906 → 6,833 | 0.978× [0.970, 1.015] | 0,045 |
| UPDATE batch, esecuzione · P95 | ms | 7,216 → 7,035 | 0.966× [0.960, 1.094] | 7,182 → 7,086 | 0.987× [0.964, 1.027] | 0,055 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,729 → 6,750 | 0.987× [0.986, 1.023] | 6,748 → 6,661 | 0.987× [0.971, 1.023] | 0,037 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 8,201 → 7,154 | 0.969× [0.862, 1.002] | 7,201 → 7,133 | 0.988× [0.914, 1.036] | 0,057 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 21,882 → 21,921 | 1.000× [0.998, 1.025] | 21,913 → 21,452 | 0.999× [0.955, 1.025] | 11,965 |
| DELETE singolo · P95 | ms | 23,224 → 22,128 | 0.965× [0.934, 0.989] | 25,904 → 23,929 | 0.933× [0.924, 0.964] | 15,057 |
| DELETE singolo · minimo dei campioni | ms | 19,933 → 19,950 | 1.003× [0.956, 1.048] | 17,965 → 19,955 | 1.110× [1.050, 1.119] | 10,895 |
| DELETE singolo · massimo dei campioni | ms | 23,932 → 24,984 | 1.044× [0.960, 1.122] | 26,897 → 26,952 | 1.040× [0.963, 1.080] | 15,956 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,430 → 16,641 | 1.013× [1.001, 1.042] | 16,293 → 16,253 | 1.009× [0.967, 1.048] | 11,950 |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,479 → 17,029 | 0.975× [0.973, 1.013] | 20,474 → 18,419 | 0.942× [0.900, 0.978] | 15,035 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 14,627 → 14,772 | 1.035× [0.949, 1.074] | 12,694 → 14,749 | 1.142× [1.083, 1.227] | 10,880 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 18,436 → 19,818 | 1.100× [0.967, 1.161] | 21,456 → 21,492 | 1.013× [0.950, 1.096] | 15,938 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,246 → 5,182 | 0.982× [0.982, 0.991] | 5,414 → 5,203 | 0.960× [0.940, 0.965] | 0,014 |
| DELETE singolo, esecuzione · P95 | ms | 5,648 → 5,250 | 0.925× [0.801, 1.071] | 5,617 → 5,464 | 0.973× [0.912, 0.998] | 0,018 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,126 → 5,082 | 0.991× [0.979, 0.998] | 5,226 → 5,077 | 0.986× [0.947, 0.993] | 0,008 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 6,667 → 5,405 | 0.830× [0.719, 0.962] | 5,619 → 5,625 | 1.014× [0.975, 1.032] | 0,021 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 20,420 → 20,740 | 1.016× [0.999, 1.038] | 21,271 → 20,325 | 0.957× [0.954, 0.996] | 11,967 |
| INSERT singolo · P95 | ms | 21,350 → 21,472 | 1.000× [0.991, 1.006] | 22,297 → 21,367 | 0.999× [0.958, 1.089] | 15,992 |
| INSERT singolo · minimo dei campioni | ms | 18,239 → 19,287 | 1.062× [0.999, 1.124] | 19,266 → 18,359 | 0.993× [0.944, 0.997] | 10,895 |
| INSERT singolo · massimo dei campioni | ms | 24,345 → 21,495 | 0.883× [0.833, 0.998] | 26,268 → 25,218 | 0.996× [0.960, 1.000] | 15,997 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,447 → 16,420 | 1.006× [0.994, 1.046] | 16,990 → 16,366 | 0.961× [0.952, 0.998] | 11,945 |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,432 → 17,414 | 0.999× [0.998, 1.005] | 18,162 → 17,431 | 1.003× [0.954, 1.114] | 15,975 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 13,890 → 15,240 | 1.109× [0.994, 1.177] | 15,219 → 14,160 | 0.985× [0.928, 1.005] | 10,874 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 20,244 → 17,487 | 0.863× [0.805, 1.002] | 22,117 → 21,050 | 0.995× [0.949, 0.997] | 15,976 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 3,953 → 3,991 | 1.009× [0.998, 1.013] | 4,047 → 3,989 | 0.984× [0.980, 0.986] | 0,019 |
| INSERT singolo, esecuzione · P95 | ms | 4,316 → 4,121 | 0.948× [0.930, 1.023] | 4,300 → 4,358 | 1.014× [1.008, 1.033] | 0,023 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 3,879 → 3,928 | 1.010× [0.998, 1.013] | 3,979 → 3,905 | 0.988× [0.982, 0.994] | 0,007 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 5,245 → 4,348 | 0.829× [0.792, 1.175] | 4,455 → 4,438 | 1.018× [0.996, 1.063] | 0,027 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 21,463 → 21,368 | 0.996× [0.950, 0.999] | 21,439 → 20,576 | 0.991× [0.960, 1.000] | 11,972 |
| UPDATE singolo · P95 | ms | 22,526 → 22,383 | 0.994× [0.982, 0.996] | 22,466 → 22,401 | 1.000× [0.961, 1.003] | 15,944 |
| UPDATE singolo · minimo dei campioni | ms | 16,539 → 15,763 | 0.953× [0.953, 0.995] | 15,686 → 15,741 | 1.063× [0.938, 1.153] | 11,814 |
| UPDATE singolo · massimo dei campioni | ms | 23,482 → 22,614 | 0.963× [0.950, 1.087] | 22,607 → 23,512 | 1.040× [0.801, 1.042] | 16,772 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,346 → 16,269 | 0.999× [0.931, 1.001] | 16,314 → 15,523 | 0.995× [0.952, 0.995] | 11,933 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,477 → 17,354 | 0.991× [0.950, 1.000] | 17,309 → 17,336 | 0.999× [0.953, 1.047] | 15,914 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 14,270 → 14,411 | 1.010× [1.004, 1.079] | 13,478 → 13,444 | 0.982× [0.963, 1.010] | 11,785 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 18,347 → 17,532 | 0.956× [0.945, 1.112] | 17,438 → 18,247 | 1.040× [0.759, 1.071] | 16,710 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 5,136 → 5,067 | 0.986× [0.980, 1.000] | 5,166 → 5,050 | 0.984× [0.970, 0.997] | 0,026 |
| UPDATE singolo, esecuzione · P95 | ms | 5,321 → 5,153 | 0.968× [0.953, 0.982] | 5,566 → 5,323 | 0.956× [0.923, 1.022] | 0,057 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 151,417 → 134,958 | 0.891× [0.649, 1.419] | 168,083 → 168,500 | 0.992× [0.978, 1.024] | 9,084 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,373 → 5,205 | 0.960× [0.957, 1.050] | 5,753 → 5,323 | 0.914× [0.860, 1.026] | 0,060 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,422 → 80,422 | 1.000× [0.999, 1.000] | 80,469 → 80,469 | 1.000× [1.000, 1.002] | 0,133 |
| File principale | MiB | 67,688 → 67,688 | 1.000× [1.000, 1.000] | 70,844 → 70,844 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,942 → 2,942 | 1.000× [1.000, 1.002] | 2,867 → 2,867 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,4356 → 0,4455 | 1.012× [0.997, 1.031] | 0,4484 → 0,4504 | 0.993× [0.991, 1.016] | 0,0061 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.653 → 2.581 | 0.973× [0.968, 1.006] | 2.653 → 2.665 | 1.017× [0.992, 1.032] | 1.732 |
| CPU di sistema | ms | 275,216 → 264,061 | 0.948× [0.947, 1.006] | 275,103 → 274,760 | 0.996× [0.983, 1.043] | 72,162 |
| CPU totale | s | 1,007 → 0,984 | 0.977× [0.975, 1.011] | 1,013 → 0,997 | 0.982× [0.972, 1.001] | 0,091 |
| CPU utente | ms | 728,845 → 723,678 | 0.988× [0.986, 1.013] | 742,510 → 724,671 | 0.981× [0.963, 0.986] | 16,735 |
| Occupazione CPU del processo | % | 34,03 → 33,74 | 0.987× [0.985, 1.011] | 34,44 → 34,01 | 0.985× [0.980, 1.022] | 5,71 |
| RSS corrente a fine telemetria | MiB | 11,312 → 11,281 | 0.997× [0.946, 1.144] | 13,328 → 13,328 | 1.002× [0.999, 1.004] | 8,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 199,137 → 199,148 | 1.000× [1.000, 1.002] | 203,094 → 203,094 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 67,129 → 67,969 | 1.008× [1.002, 1.013] | 68,152 → 69,389 | 1.009× [1.003, 1.021] | 2,286 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,290 → 1,305 | 1.000× [0.998, 1.022] | 1,332 → 1,318 | 0.989× [0.982, 0.995] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 156 → 150 | 0.962× [0.801, 1.558] | 220 → 220 | 0.995× [0.995, 1.005] | 126 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,312 → 11,281 | 0.997× [0.946, 1.144] | 13,328 → 13,328 | 1.002× [0.999, 1.004] | 8,797 |
| Intervallo wall della telemetria | s | 2,967 → 2,930 | 0.992× [0.988, 1.001] | 2,980 → 2,927 | 0.991× [0.979, 0.997] | 1,516 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 11,76 → 13,46 | 1.068× [1.056, 1.225] | 12,19 → 12,79 | 1.048× [1.036, 1.067] | 96,30 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 15,75 → 16,26 | 1.032× [1.018, 1.039] | 15,98 → 16,22 | 1.016× [0.983, 1.024] | 91.254,75 |
| DELETE batch · frequenza di servizio | op/s | 6,73 → 7,37 | 1.046× [1.041, 1.141] | 6,93 → 7,19 | 1.038× [1.013, 1.040] | 96,20 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 11,59 → 16,80 | 1.041× [0.972, 1.524] | 12,22 → 12,66 | 0.983× [0.979, 1.065] | 84,24 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 28,82 → 29,17 | 1.011× [0.990, 1.033] | 28,62 → 27,98 | 0.978× [0.960, 1.076] | 30.417,94 |
| INSERT batch · frequenza di servizio | op/s | 8,27 → 10,66 | 1.032× [0.979, 1.344] | 8,61 → 8,89 | 0.981× [0.973, 1.069] | 84,01 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 12,14 → 17,50 | 1.017× [0.979, 1.466] | 12,23 → 12,79 | 0.967× [0.511, 1.046] | 83,19 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 15,94 → 16,33 | 1.020× [1.012, 1.036] | 16,10 → 16,34 | 1.015× [0.995, 1.021] | 29.641,93 |
| UPDATE batch · frequenza di servizio | op/s | 6,90 → 8,46 | 1.027× [0.993, 1.233] | 6,95 → 7,19 | 0.981× [0.641, 1.035] | 82,98 |
| Consolidamento | ms | 0 → 0 | — | 110,157 → 107,220 | 0.994× [0.973, 1.000] | 0 |
| Commit in preparazione | ms | 87,003 → 57,948 | 0.992× [0.650, 0.994] | 80,244 → 81,269 | 1.030× [0.923, 1.259] | 14,664 |
| Caricamento in preparazione | ms | 20,604 → 20,219 | 0.981× [0.974, 1.002] | 20,578 → 20,350 | 0.989× [0.969, 1.002] | 48,014 |
| Preparazione | ms | 127,915 → 103,288 | 0.953× [0.761, 1.058] | 238,317 → 242,554 | 1.037× [0.976, 1.078] | 72,890 |
| Apertura e schema in preparazione | ms | 26,136 → 24,724 | 0.946× [0.854, 1.411] | 26,752 → 28,198 | 1.062× [1.027, 1.308] | 10,400 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 56,20 → 57,97 | 0.959× [0.917, 1.060] | 25,97 → 25,03 | 1.008× [0.964, 1.021] | 83,46 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 22,14 → 22,36 | 1.004× [1.000, 1.014] | 21,75 → 22,12 | 1.017× [1.009, 1.029] | 107.139,03 |
| DELETE singolo · frequenza di servizio | op/s | 15,95 → 16,18 | 0.988× [0.987, 1.019] | 11,77 → 11,75 | 1.013× [0.999, 1.014] | 83,39 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 59,21 → 60,65 | 1.022× [0.795, 1.024] | 25,21 → 24,86 | 0.986× [0.965, 1.002] | 85,58 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 29,03 → 29,64 | 1.025× [1.000, 1.031] | 28,88 → 29,17 | 1.006× [0.995, 1.050] | 144.293,20 |
| INSERT singolo · frequenza di servizio | op/s | 19,36 → 19,91 | 1.008× [0.950, 1.029] | 13,25 → 13,45 | 1.004× [0.978, 1.015] | 85,53 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 52,48 → 61,53 | 0.913× [0.882, 1.172] | 53,94 → 50,74 | 1.000× [0.941, 1.024] | 84,06 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 31,50 → 33,70 | 1.093× [1.034, 1.125] | 32,29 → 33,62 | 1.013× [0.987, 1.075] | 99.585,06 |
| UPDATE singolo · frequenza di servizio | op/s | 19,68 → 21,77 | 1.029× [0.968, 1.142] | 19,97 → 20,39 | 1.008× [0.999, 1.021] | 83,98 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 148,510 → 119,966 | 0.958× [0.791, 0.973] | 143,450 → 139,589 | 0.973× [0.959, 1.018] | 11,954 |
| DELETE batch · minimo dei campioni | ms | 143,396 → 119,765 | 0.956× [0.828, 0.986] | 142,342 → 137,507 | 0.966× [0.957, 1.016] | 7,241 |
| DELETE batch · massimo dei campioni | ms | 153,705 → 142,378 | 0.952× [0.926, 0.995] | 147,341 → 140,424 | 0.953× [0.933, 0.968] | 11,987 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 85,569 → 58,900 | 0.933× [0.660, 0.943] | 81,227 → 78,068 | 0.947× [0.936, 1.034] | 11,942 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 80,460 → 58,859 | 0.908× [0.719, 0.995] | 80,100 → 78,034 | 0.970× [0.924, 0.995] | 7,224 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 89,123 → 80,840 | 0.967× [0.907, 1.031] | 83,156 → 78,547 | 0.945× [0.883, 0.950] | 11,978 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 62,729 → 61,537 | 0.978× [0.973, 1.010] | 62,331 → 61,156 | 0.981× [0.981, 0.985] | 0,008 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 62,448 → 61,307 | 0.975× [0.974, 1.003] | 62,242 → 60,526 | 0.974× [0.972, 0.985] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 65,864 → 61,903 | 0.940× [0.938, 0.955] | 63,144 → 62,390 | 0.986× [0.972, 1.096] | 0,016 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 120,985 → 92,018 | 0.975× [0.727, 0.989] | 116,679 → 112,765 | 1.022× [0.949, 1.023] | 11,999 |
| INSERT batch · minimo dei campioni | ms | 114,854 → 90,673 | 0.965× [0.758, 1.088] | 113,789 → 111,954 | 1.026× [0.950, 1.027] | 10,776 |
| INSERT batch · massimo dei campioni | ms | 122,907 → 102,178 | 0.967× [0.748, 0.996] | 118,000 → 112,783 | 1.010× [0.910, 1.033] | 12,936 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 85,843 → 57,614 | 0.966× [0.642, 0.974] | 81,635 → 78,673 | 0.983× [0.948, 1.019] | 11,976 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 80,439 → 56,462 | 0.965× [0.661, 1.141] | 79,548 → 78,658 | 1.011× [0.989, 1.034] | 10,728 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 88,568 → 67,764 | 0.952× [0.665, 0.990] | 83,955 → 79,571 | 1.033× [0.886, 1.035] | 12,908 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 34,597 → 34,403 | 0.997× [0.989, 1.007] | 34,883 → 34,732 | 0.991× [0.977, 1.033] | 0,027 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 34,338 → 33,940 | 0.986× [0.974, 1.010] | 34,034 → 33,630 | 0.990× [0.950, 1.015] | 0,022 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 35,141 → 34,446 | 0.996× [0.932, 1.013] | 35,741 → 37,925 | 1.061× [0.868, 1.101] | 0,051 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 144,246 → 118,732 | 0.973× [0.813, 0.992] | 144,089 → 138,412 | 1.000× [0.961, 1.020] | 12,029 |
| UPDATE batch · minimo dei campioni | ms | 143,164 → 116,486 | 0.982× [0.801, 0.994] | 142,406 → 137,572 | 0.979× [0.966, 1.006] | 9,655 |
| UPDATE batch · massimo dei campioni | ms | 147,175 → 120,434 | 0.968× [0.818, 1.034] | 145,173 → 141,149 | 1.031× [0.972, 2.546] | 12,226 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 82,977 → 57,375 | 0.986× [0.673, 0.993] | 81,645 → 77,687 | 0.996× [0.952, 1.025] | 11,990 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 80,867 → 56,643 | 0.997× [0.666, 1.007] | 81,598 → 77,129 | 0.968× [0.945, 1.012] | 9,641 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 83,000 → 58,736 | 0.962× [0.708, 1.070] | 82,060 → 79,715 | 1.093× [0.971, 3.443] | 12,183 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 62,439 → 61,448 | 0.992× [0.983, 0.994] | 62,443 → 61,157 | 0.990× [0.972, 1.006] | 0,038 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 61,845 → 60,600 | 0.982× [0.968, 0.989] | 61,311 → 60,889 | 0.994× [0.990, 0.995] | 0,013 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 64,174 → 61,965 | 0.961× [0.946, 0.988] | 63,112 → 61,433 | 0.973× [0.970, 1.020] | 0,047 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 62,979 → 61,905 | 0.986× [0.966, 1.000] | 64,238 → 63,896 | 0.995× [0.974, 0.999] | 11,992 |
| DELETE singolo · minimo dei campioni | ms | 61,228 → 60,767 | 1.000× [0.992, 1.061] | 63,442 → 62,791 | 0.982× [0.966, 1.008] | 11,197 |
| DELETE singolo · massimo dei campioni | ms | 63,905 → 63,790 | 0.998× [0.985, 1.036] | 126,730 → 128,573 | 0.991× [0.984, 1.015] | 12,012 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 18,850 → 17,728 | 0.975× [0.898, 0.978] | 18,737 → 19,103 | 0.990× [0.960, 1.020] | 11,972 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 15,646 → 15,934 | 0.993× [0.977, 1.440] | 16,583 → 18,926 | 1.086× [0.987, 1.141] | 11,193 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 18,887 → 18,168 | 0.993× [0.962, 1.152] | 80,200 → 81,810 | 0.981× [0.975, 1.020] | 12,007 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 45,240 → 44,757 | 0.994× [0.977, 1.003] | 45,686 → 44,792 | 0.978× [0.963, 1.003] | 0,005 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 44,566 → 43,844 | 0.994× [0.983, 1.010] | 45,286 → 44,431 | 0.981× [0.971, 0.983] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 45,688 → 45,649 | 1.000× [0.987, 1.000] | 47,171 → 46,715 | 0.987× [0.981, 0.990] | 0,019 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 52,611 → 50,517 | 0.998× [0.958, 1.067] | 53,821 → 52,512 | 0.991× [0.976, 0.994] | 11,948 |
| INSERT singolo · minimo dei campioni | ms | 49,606 → 48,236 | 0.996× [0.972, 1.128] | 52,555 → 52,455 | 0.998× [0.981, 0.998] | 11,006 |
| INSERT singolo · massimo dei campioni | ms | 52,748 → 52,037 | 0.982× [0.976, 0.987] | 120,102 → 118,118 | 0.996× [0.983, 1.055] | 12,094 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 18,250 → 16,551 | 0.995× [0.907, 1.181] | 18,527 → 18,920 | 0.994× [0.982, 1.021] | 11,941 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 13,981 → 15,055 | 1.056× [1.011, 1.899] | 15,876 → 18,720 | 1.023× [0.917, 1.179] | 10,999 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 18,436 → 18,154 | 0.985× [0.934, 1.020] | 84,586 → 83,050 | 0.993× [0.982, 1.079] | 12,084 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 34,497 → 33,842 | 0.981× [0.957, 1.001] | 34,487 → 34,263 | 0.994× [0.950, 1.021] | 0,007 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 34,019 → 33,475 | 0.980× [0.968, 1.006] | 34,027 → 33,591 | 0.987× [0.986, 0.996] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 34,757 → 34,406 | 0.993× [0.951, 1.001] | 35,204 → 35,089 | 0.998× [0.924, 1.002] | 0,009 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 65,430 → 60,218 | 1.007× [0.887, 1.037] | 63,659 → 62,292 | 0.979× [0.973, 0.991] | 11,998 |
| UPDATE singolo · minimo dei campioni | ms | 19,185 → 17,168 | 0.895× [0.770, 1.090] | 23,881 → 21,874 | 0.945× [0.913, 0.992] | 10,777 |
| UPDATE singolo · massimo dei campioni | ms | 65,715 → 61,600 | 0.966× [0.859, 1.040] | 63,743 → 64,140 | 1.006× [0.994, 1.043] | 12,019 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 19,011 → 16,958 | 1.010× [0.836, 1.184] | 18,113 → 19,194 | 1.042× [1.022, 1.060] | 11,991 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 17,301 → 15,857 | 1.109× [0.917, 1.310] | 15,726 → 18,005 | 0.968× [0.944, 1.327] | 10,760 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 20,857 → 17,909 | 1.055× [0.815, 1.111] | 23,685 → 21,676 | 0.963× [0.913, 0.992] | 12,010 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 46,522 → 43,928 | 0.944× [0.921, 0.965] | 45,055 → 44,286 | 0.976× [0.967, 0.983] | 0,008 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 167,333 → 163,250 | 0.960× [0.945, 1.060] | 201,042 → 199,833 | 1.025× [0.928, 1.028] | 7,541 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 48,129 → 44,833 | 0.908× [0.840, 0.970] | 47,083 → 44,739 | 0.992× [0.897, 1.050] | 0,015 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,844 → 96,875 | 1.000× [1.000, 1.000] | 130,188 → 130,188 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 91,266 → 91,266 | 1.000× [1.000, 1.000] | 120,938 → 120,938 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,674 → 3,674 | 1.000× [1.000, 1.022] | 3,248 → 3,248 | 1.000× [1.000, 1.000] | 0,399 |
| Potenza media attribuita | W | 0,9051 → 1,0299 | 1.007× [1.000, 1.157] | 0,9056 → 0,9224 | 1.004× [0.884, 1.019] | 0,0372 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 751 → 760 | 1.004× [0.977, 1.030] | 897 → 898 | 1.010× [0.966, 1.014] | 226 |
| CPU di sistema | ms | 256,752 → 244,207 | 0.930× [0.920, 1.057] | 272,339 → 274,346 | 1.009× [0.884, 1.041] | 7,611 |
| CPU totale | s | 1,293 → 1,272 | 0.978× [0.977, 0.991] | 1,372 → 1,358 | 0.995× [0.966, 1.000] | 0,028 |
| CPU utente | s | 1,040 → 1,028 | 0.988× [0.976, 0.993] | 1,093 → 1,084 | 0.990× [0.988, 0.991] | 0,020 |
| Occupazione CPU del processo | % | 67,94 → 76,73 | 1.001× [0.984, 1.129] | 68,87 → 68,52 | 0.995× [0.883, 1.004] | 12,03 |
| RSS corrente a fine telemetria | MiB | 25,531 → 25,531 | 0.998× [0.996, 1.004] | 25,781 → 25,781 | 0.998× [0.996, 1.001] | 23,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 335,285 → 335,285 | 1.000× [1.000, 1.022] | 392,805 → 392,805 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 176,413 → 202,228 | 1.010× [1.006, 1.182] | 196,278 → 202,107 | 1.003× [0.888, 1.030] | 2,024 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,706 → 1,707 | 1.001× [0.991, 1.001] | 1,812 → 1,793 | 0.996× [0.989, 1.001] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 809 → 806 | 0.991× [0.988, 1.004] | 802 → 797 | 0.994× [0.985, 0.996] | 994 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,531 → 25,531 | 0.998× [0.996, 1.004] | 25,781 → 25,781 | 0.998× [0.996, 1.001] | 23,719 |
| Intervallo wall della telemetria | s | 1,901 → 1,658 | 0.990× [0.865, 0.994] | 2,001 → 1,944 | 0.997× [0.971, 1.127] | 0,235 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,487 |
| Preparazione e interruzione del processo figlio | ms | 51,556 → 52,305 | 1.009× [0.968, 1.015] | 72,861 → 74,114 | 0.972× [0.957, 1.172] | 28,249 |
| Riapertura | ms | 4,356 → 0,270 | 0.061× [0.059, 0.070] | 4,323 → 0,360 | 0.083× [0.060, 0.108] | 0,641 |
| Preparazione | ms | 51,556 → 52,305 | 1.009× [0.968, 1.015] | 72,861 → 74,114 | 0.972× [0.957, 1.172] | 28,249 |
| Verifica dei risultati | µs | 301,250 → 266,625 | 0.986× [0.845, 1.027] | 370,125 → 445,375 | 1.203× [1.063, 1.218] | 178,792 |
| Durata totale del recupero nel processo padre | ms | 4,641 → 0,550 | 0.116× [0.115, 0.137] | 4,710 → 0,824 | 0.175× [0.132, 0.208] | 9,543 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 384 → 384 | 1.000× [1.000, 1.000] | 656 → 656 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 384 → 384 | 1.000× [1.000, 1.000] | 656 → 656 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 384 → 384 | 1.000× [1.000, 1.000] | 656 → 656 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,797 → 6,828 | 1.005× [1.002, 1.007] | 6,984 → 7 | 1.002× [1.000, 1.007] | 6,750 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0,0395 → 0 | 0.000× [0.000, 0.000] | 0,0400 → 0 | 0.000× [0.000, 0.000] | 0,0929 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 3 → 0 | 0.000× [0.000, 0.000] | 4 → 0 | 0.000× [0.000, 0.000] | 10 |
| CPU di sistema | µs | 365 → 306 | 0.925× [0.795, 0.926] | 396 → 436 | 1.074× [0.948, 1.394] | 849 |
| CPU totale | ms | 0,652 → 0,559 | 0.933× [0.820, 0.969] | 0,734 → 0,834 | 1.118× [0.992, 1.313] | 1,232 |
| CPU utente | µs | 287 → 253 | 0.943× [0.852, 1.024] | 338 → 398 | 1.171× [1.045, 1.219] | 326 |
| Occupazione CPU del processo | % | 14,32 → 101,63 | 7.097× [7.064, 8.063] | 15,84 → 101,42 | 6.387× [6.307, 7.537] | 11,31 |
| RSS corrente a fine telemetria | MiB | 6,797 → 6,828 | 1.005× [1.002, 1.007] | 6,984 → 7 | 1.002× [1.000, 1.007] | 6,734 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,637 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 6,549 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 181,746 → 0 | 0.000× [0.000, 0.000] | 182,240 → 0 | 0.000× [0.000, 0.000] | 973,461 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 85 | 1.012× [1.000, 1.024] | 96 → 96 | 1.000× [0.990, 1.021] | 84 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,797 → 6,828 | 1.005× [1.002, 1.007] | 6,984 → 7 | 1.002× [1.000, 1.007] | 6,750 |
| Intervallo wall della telemetria | ms | 4,641 → 0,550 | 0.116× [0.115, 0.137] | 4,710 → 0,824 | 0.175× [0.132, 0.208] | 9,543 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,043 |
| Preparazione e interruzione del processo figlio | ms | 63,223 → 61,718 | 0.976× [0.965, 1.068] | 86,926 → 91,085 | 1.004× [0.911, 1.074] | 35,875 |
| Riapertura | ms | 5,238 → 0,277 | 0.051× [0.051, 0.062] | 4,427 → 0,278 | 0.063× [0.061, 0.065] | 0,585 |
| Preparazione | ms | 63,223 → 61,718 | 0.976× [0.965, 1.068] | 86,926 → 91,085 | 1.004× [0.911, 1.074] | 35,875 |
| Verifica dei risultati | ms | 1,798 → 1,685 | 0.946× [0.896, 1.031] | 1,972 → 1,908 | 0.957× [0.931, 1.012] | 1,702 |
| Durata totale del recupero nel processo padre | ms | 7,047 → 1,976 | 0.280× [0.263, 0.322] | 6,431 → 2,198 | 0.342× [0.336, 0.345] | 10,588 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,172 → 1,172 | 1.000× [1.000, 1.000] | 2,359 → 2,359 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,172 → 1,172 | 1.000× [1.000, 1.000] | 2,359 → 2,359 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,172 → 1,172 | 1.000× [1.000, 1.000] | 2,359 → 2,359 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,188 → 8,203 | 1.004× [1.002, 1.006] | 8,375 → 8,391 | 1.004× [1.002, 1.004] | 8,234 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0,0337 → 0 | 0.000× [0.000, 0.000] | 0,0316 → 0 | 0.000× [0.000, 0.000] | 0,2743 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 5 → 0 | 0.000× [0.000, 0.000] | 3 → 0 | 0.000× [0.000, 0.000] | 11 |
| CPU di sistema | ms | 0,618 → 0,556 | 0.905× [0.844, 0.994] | 0,655 → 0,566 | 0.922× [0.813, 0.933] | 1,041 |
| CPU totale | ms | 2,113 → 1,984 | 0.939× [0.928, 1.007] | 2,293 → 2,208 | 0.955× [0.933, 0.997] | 2,619 |
| CPU utente | ms | 1,480 → 1,428 | 0.965× [0.954, 1.012] | 1,629 → 1,600 | 0.982× [0.963, 1.026] | 1,592 |
| Occupazione CPU del processo | % | 29,98 → 100,46 | 3.351× [3.129, 3.533] | 35,97 → 100,47 | 2.793× [2.779, 2.890] | 24,74 |
| RSS corrente a fine telemetria | MiB | 8,188 → 8,203 | 1.004× [1.002, 1.006] | 8,375 → 8,391 | 1.004× [1.002, 1.004] | 8,203 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,476 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,903 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0,207 → 0 | 0.000× [0.000, 0.000] | 0,203 → 0 | 0.000× [0.000, 0.000] | 2,912 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 173 → 173 | 1.006× [1.000, 1.012] | 185 → 185 | 1.005× [1.000, 1.005] | 178 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,188 → 8,203 | 1.004× [1.002, 1.006] | 8,375 → 8,391 | 1.004× [1.002, 1.004] | 8,234 |
| Intervallo wall della telemetria | ms | 7,047 → 1,976 | 0.280× [0.263, 0.322] | 6,431 → 2,198 | 0.342× [0.336, 0.345] | 10,588 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 19,966 → 19,995 | 1.000× [1.000, 1.003] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.058,32 → 8.610,19 | 0.960× [0.951, 0.993] | 6.319,11 → 6.189,87 | 0.962× [0.930, 0.991] | 8.441,63 |
| JOIN e aggregazione · frequenza di servizio | op/s | 4.789,32 → 4.523,65 | 0.955× [0.930, 0.999] | 3.569,33 → 3.471,07 | 0.966× [0.960, 0.994] | 5.288,90 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.904,87 → 4.749,37 | 0.990× [0.968, 1.000] | 3.917,57 → 3.787,76 | 0.966× [0.961, 0.967] | 4.446,13 |
| Commit in preparazione | ms | 18,569 → 18,646 | 1.004× [0.950, 1.010] | 18,506 → 18,656 | 1.010× [1.001, 1.050] | 8,681 |
| Caricamento in preparazione | ms | 1,610 → 1,533 | 0.952× [0.939, 1.006] | 1,550 → 1,552 | 1.003× [0.916, 1.020] | 0,531 |
| Preparazione | ms | 78,353 → 78,271 | 1.004× [0.934, 1.005] | 98,856 → 98,944 | 1.002× [0.988, 1.015] | 28,720 |
| Apertura e schema in preparazione | ms | 58,157 → 58,083 | 1.003× [0.913, 1.023] | 58,713 → 58,708 | 1.002× [0.978, 1.009] | 19,398 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 13.833,26 → 13.309,31 | 0.962× [0.958, 0.998] | 6.773,15 → 6.416,85 | 0.947× [0.907, 1.009] | 47.453,98 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.599,09 → 12.133,78 | 0.963× [0.961, 0.968] | 9.005,63 → 8.630,61 | 0.951× [0.925, 0.999] | 10.601,17 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 105,312 → 104,771 | 1.002× [0.992, 1.004] | 141,708 → 141,646 | 1.002× [0.998, 1.128] | 115,979 |
| Scansione completa · P95 | µs | 110,166 → 130,042 | 1.166× [1.052, 1.189] | 196,417 → 207,375 | 1.184× [1.024, 1.519] | 122,667 |
| Scansione completa · minimo dei campioni | µs | 102,834 → 103,416 | 1.005× [0.998, 1.011] | 138,750 → 137,250 | 0.988× [0.984, 0.995] | 114,375 |
| Scansione completa · massimo dei campioni | µs | 207,875 → 233,666 | 1.086× [0.993, 1.160] | 331,166 → 335,500 | 1.070× [1.003, 1.119] | 152,958 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 201,916 → 202,042 | 0.994× [0.993, 1.028] | 256,312 → 256,938 | 1.002× [0.982, 1.074] | 186,750 |
| JOIN e aggregazione · P95 | µs | 217,875 → 251,667 | 1.169× [0.993, 1.174] | 324,208 → 369,083 | 1.129× [1.083, 1.163] | 196,583 |
| JOIN e aggregazione · minimo dei campioni | µs | 198,167 → 197,291 | 0.995× [0.989, 1.005] | 253 → 248,125 | 0.986× [0.975, 0.988] | 183,833 |
| JOIN e aggregazione · massimo dei campioni | µs | 314,875 → 397,291 | 1.228× [1.078, 1.262] | 485,625 → 532,541 | 1.097× [1.018, 1.115] | 214,792 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 198,813 → 195,083 | 0.981× [0.960, 1.000] | 234,521 → 238,500 | 1.016× [0.993, 1.132] | 222,250 |
| Ordinamento non indicizzato · P95 | µs | 218,125 → 248,459 | 1.125× [1.002, 1.139] | 341,667 → 349,416 | 1.023× [0.981, 1.200] | 229,750 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 197,083 → 193,916 | 0.984× [0.961, 1.003] | 230,875 → 229,917 | 0.996× [0.977, 1.032] | 220,584 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 245,917 → 284,250 | 1.156× [0.988, 1.162] | 382,042 → 388,708 | 1.025× [0.985, 1.159] | 261,917 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 67,271 → 67,688 | 1.006× [0.999, 1.008] | 135,250 → 135,812 | 1.004× [0.990, 1.124] | 18,938 |
| JOIN di tre tabelle · P95 | µs | 78,750 → 86,250 | 1.135× [1.025, 1.162] | 172,375 → 209,083 | 1.213× [1.175, 1.461] | 28,292 |
| JOIN di tre tabelle · minimo dei campioni | µs | 62,375 → 62,167 | 0.995× [0.985, 1.005] | 129,333 → 130,625 | 1.010× [0.986, 1.018] | 18,334 |
| JOIN di tre tabelle · massimo dei campioni | µs | 159,250 → 168,166 | 1.050× [1.017, 1.067] | 290,875 → 301,459 | 1.050× [0.978, 1.195] | 43,292 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 77,125 → 76,979 | 0.998× [0.990, 1.021] | 104,584 → 103,792 | 0.992× [0.988, 1.104] | 90,875 |
| Funzione finestra di rango · P95 | µs | 83 → 97,666 | 1.189× [1.028, 1.209] | 126,625 → 152,500 | 1.209× [1.167, 1.214] | 105,833 |
| Funzione finestra di rango · minimo dei campioni | µs | 75,833 → 76 | 1.002× [0.984, 1.017] | 101,792 → 102,125 | 1.001× [0.997, 1.016] | 89,750 |
| Funzione finestra di rango · massimo dei campioni | µs | 101,375 → 113,375 | 1.066× [1.054, 1.145] | 170,959 → 171,375 | 1.025× [1.000, 1.191] | 133,917 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,578 → 0,578 | 1.000× [1.000, 1.000] | 1,094 → 1,094 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,578 → 0,578 | 1.000× [1.000, 1.000] | 1,094 → 1,094 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 0,9606 → 0,8140 | 0.860× [0.843, 0.992] | 1,1914 → 1,1007 | 0.894× [0.394, 0.998] | 0,9486 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 1,051 → 1,127 | 1.058× [1.027, 1.072] | 2,013 → 2,088 | 1.037× [1.006, 1.107] | 0,229 |
| CPU totale | ms | 14,708 → 15,422 | 1.036× [1.005, 1.050] | 20,341 → 20,940 | 1.042× [1.000, 1.059] | 14,181 |
| CPU utente | ms | 13,657 → 14,237 | 1.034× [1.003, 1.049] | 18,329 → 18,852 | 1.043× [0.999, 1.053] | 13,941 |
| Occupazione CPU del processo | % | 100,06 → 100,05 | 1.000× [1.000, 1.000] | 100,06 → 100,06 | 1.000× [0.998, 1.000] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,172 → 9,344 | 1.024× [1.019, 1.024] | 9,953 → 10,109 | 1.014× [1.005, 1.036] | 7,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,121 → 12,545 | 0.890× [0.885, 0.997] | 24,221 → 23,034 | 0.932× [0.418, 0.998] | 13,449 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 81 → 90 | 1.123× [1.099, 1.169] | 84 → 91 | 1.083× [0.989, 1.225] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,172 → 9,344 | 1.024× [1.019, 1.024] | 9,953 → 10,109 | 1.014× [1.005, 1.036] | 7,297 |
| Intervallo wall della telemetria | ms | 14,700 → 15,412 | 1.036× [1.005, 1.050] | 20,330 → 20,927 | 1.042× [1.000, 1.061] | 14,174 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 27,891 → 27,018 | 0.964× [0.961, 0.969] | 0 |
| Scansione completa · frequenza di servizio | op/s | 997,05 → 1.007,58 | 1.007× [0.999, 1.016] | 811,52 → 817,25 | 1.019× [0.985, 1.059] | 912,52 |
| JOIN e aggregazione · frequenza di servizio | op/s | 289,63 → 284,67 | 0.990× [0.983, 0.998] | 275,19 → 272,62 | 0.983× [0.910, 0.994] | 542,89 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 375,41 → 377,44 | 1.005× [1.000, 1.008] | 345,90 → 343,55 | 1.006× [0.993, 1.021] | 405,32 |
| Commit in preparazione | ms | 21,600 → 22,702 | 1.003× [0.999, 1.056] | 21,691 → 21,668 | 0.954× [0.778, 1.008] | 9,237 |
| Caricamento in preparazione | ms | 3,872 → 3,678 | 0.927× [0.857, 1.021] | 3,651 → 3,668 | 1.005× [0.979, 1.083] | 4,756 |
| Preparazione | ms | 83,992 → 82,809 | 0.992× [0.779, 1.019] | 114,621 → 113,161 | 0.987× [0.912, 1.032] | 33,833 |
| Apertura e schema in preparazione | ms | 58,255 → 57,450 | 0.986× [0.667, 1.011] | 60,257 → 59,736 | 0.991× [0.929, 1.091] | 19,573 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 12.329,03 → 11.874,58 | 0.974× [0.963, 0.991] | 6.505,17 → 6.547,09 | 1.000× [0.980, 1.006] | 41.184,04 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.869,47 → 11.703,74 | 0.996× [0.955, 1.000] | 8.923,59 → 8.830,84 | 0.991× [0.990, 0.993] | 9.845,15 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,958 → 0,962 | 1.000× [0.993, 1.009] | 1,196 → 1,189 | 0.978× [0.942, 1.030] | 1,069 |
| Scansione completa · minimo dei campioni | ms | 0,945 → 0,948 | 1.004× [1.003, 1.007] | 1,172 → 1,172 | 1.001× [0.941, 1.022] | 1,063 |
| Scansione completa · massimo dei campioni | ms | 1,298 → 1,215 | 0.936× [0.855, 1.005] | 1,532 → 1,474 | 0.957× [0.952, 0.965] | 1,250 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 3,448 → 3,501 | 1.003× [0.997, 1.015] | 3,614 → 3,643 | 1.017× [1.005, 1.118] | 1,841 |
| JOIN e aggregazione · minimo dei campioni | ms | 3,380 → 3,445 | 0.996× [0.993, 1.019] | 3,584 → 3,604 | 1.015× [1.004, 1.110] | 1,828 |
| JOIN e aggregazione · massimo dei campioni | ms | 3,587 → 3,658 | 1.026× [1.016, 1.105] | 3,803 → 3,848 | 1.007× [1.000, 1.012] | 1,864 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,657 → 2,626 | 0.995× [0.988, 0.998] | 2,872 → 2,894 | 0.987× [0.977, 1.008] | 2,461 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,596 → 2,568 | 0.996× [0.983, 1.005] | 2,829 → 2,794 | 0.988× [0.964, 1.012] | 2,443 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,786 → 2,790 | 0.999× [0.996, 1.010] | 3,033 → 3,018 | 0.996× [0.982, 1.005] | 2,560 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 73,292 → 75,750 | 1.007× [0.995, 1.043] | 145,562 → 144,688 | 1.012× [0.984, 1.027] | 20,500 |
| JOIN di tre tabelle · minimo dei campioni | µs | 57,250 → 60,333 | 1.055× [1.011, 1.064] | 129,750 → 137,250 | 1.061× [0.978, 1.094] | 16,709 |
| JOIN di tre tabelle · massimo dei campioni | µs | 146,292 → 144,042 | 1.002× [0.985, 1.087] | 219,417 → 217,750 | 0.983× [0.914, 0.992] | 43,375 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 81,604 → 83,562 | 1.031× [1.024, 1.031] | 110,854 → 111,750 | 1.006× [1.001, 1.008] | 97,146 |
| Funzione finestra di rango · minimo dei campioni | µs | 78,083 → 79,833 | 1.028× [0.994, 1.029] | 106,250 → 109,166 | 1.009× [0.991, 1.027] | 91,208 |
| Funzione finestra di rango · massimo dei campioni | µs | 100,708 → 97,667 | 0.970× [0.858, 1.094] | 126,750 → 128,167 | 0.994× [0.991, 1.024] | 131,833 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,375 → 1,375 | 1.000× [1.000, 1.000] | 2,812 → 2,812 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,375 → 1,375 | 1.000× [1.000, 1.000] | 2,812 → 2,812 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,545 → 2,545 | 1.000× [1.000, 1.000] | 1,244 → 1,244 | 1.000× [1.000, 1.000] | 0 |
| Potenza media attribuita | W | 1,4032 → 1,4086 | 1.002× [1.001, 1.010] | 1,3707 → 1,3654 | 0.994× [0.982, 1.001] | 1,1481 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [0.952, 1.000] | 16 → 16 | 1.000× [1.000, 1.438] | 0 |
| CPU di sistema | ms | 10,907 → 11,057 | 1.004× [0.978, 1.014] | 11,883 → 11,813 | 0.997× [0.987, 1.221] | 0,338 |
| CPU totale | ms | 62,206 → 62,351 | 1.001× [0.994, 1.005] | 68,147 → 68,451 | 1.004× [1.002, 1.028] | 49,034 |
| CPU utente | ms | 51,143 → 51,197 | 1.005× [0.990, 1.007] | 56,297 → 56,638 | 1.005× [0.986, 1.006] | 48,698 |
| Occupazione CPU del processo | % | 98,43 → 98,44 | 1.000× [0.996, 1.000] | 98,56 → 98,56 | 1.000× [0.999, 1.000] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,203 → 11,375 | 1.013× [1.001, 1.024] | 13,109 → 13,234 | 1.008× [1.008, 1.012] | 9,406 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,500 → 3,500 | 1.000× [1.000, 1.000] | 3,500 → 3,500 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 55,391 → 55,266 | 0.995× [0.995, 1.006] | 50,627 → 50,394 | 0.995× [0.972, 0.998] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 88,666 → 89,208 | 1.006× [1.004, 1.007] | 94,936 → 94,833 | 1.003× [0.999, 1.010] | 56,283 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 124 → 129 | 1.016× [0.977, 1.074] | 129 → 134 | 1.039× [1.039, 1.047] | 163 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,203 → 11,375 | 1.013× [1.001, 1.024] | 13,109 → 13,234 | 1.008× [1.008, 1.012] | 9,406 |
| Intervallo wall della telemetria | ms | 63,188 → 63,330 | 1.005× [0.994, 1.005] | 69,133 → 69,453 | 1.005× [1.002, 1.029] | 49,025 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 117,090 → 112,258 | 0.984× [0.818, 1.001] | 0 |
| Scansione completa · frequenza di servizio | op/s | 93,17 → 93,61 | 1.001× [0.938, 1.006] | 80,53 → 77,82 | 0.968× [0.951, 1.012] | 86,09 |
| JOIN e aggregazione · frequenza di servizio | op/s | 33,84 → 34,17 | 1.017× [0.984, 1.064] | 32,84 → 32,32 | 0.973× [0.971, 0.984] | 42,59 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 42,93 → 43,17 | 1.006× [0.990, 1.010] | 40,04 → 40,04 | 0.993× [0.989, 1.014] | 29,61 |
| Commit in preparazione | ms | 83,253 → 86,698 | 1.018× [1.011, 1.239] | 83,852 → 82,895 | 0.986× [0.948, 0.989] | 15,831 |
| Caricamento in preparazione | ms | 21,894 → 21,108 | 0.977× [0.964, 0.978] | 22,424 → 21,865 | 0.982× [0.914, 1.007] | 48,715 |
| Preparazione | ms | 164,193 → 165,509 | 1.020× [0.998, 1.118] | 283,539 → 278,071 | 0.976× [0.903, 0.989] | 84,134 |
| Apertura e schema in preparazione | ms | 58,034 → 60,016 | 0.992× [0.954, 1.038] | 62,904 → 60,769 | 0.971× [0.956, 1.004] | 19,727 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 7.025,09 → 7.238,37 | 1.015× [0.894, 1.168] | 4.624,86 → 4.533,43 | 1.002× [0.920, 1.006] | 21.232,62 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.430,25 → 10.244,75 | 0.966× [0.946, 0.982] | 8.069,92 → 7.902,54 | 0.981× [0.979, 0.982] | 7.568,59 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 11,076 → 11,038 | 0.999× [0.987, 1.138] | 11,785 → 13,119 | 1.114× [0.988, 1.128] | 11,026 |
| Scansione completa · minimo dei campioni | ms | 9,697 → 9,722 | 0.995× [0.990, 1.037] | 11,730 → 11,852 | 1.010× [1.000, 1.017] | 10,935 |
| Scansione completa · massimo dei campioni | ms | 11,248 → 11,386 | 1.014× [0.993, 1.028] | 13,808 → 13,608 | 0.993× [0.964, 1.019] | 12,895 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 29,599 → 29,407 | 0.982× [0.917, 1.029] | 30,427 → 30,998 | 1.021× [1.019, 1.027] | 23,481 |
| JOIN e aggregazione · minimo dei campioni | ms | 29,246 → 28,772 | 0.988× [0.968, 1.017] | 30,157 → 30,584 | 1.020× [1.012, 1.023] | 23,393 |
| JOIN e aggregazione · massimo dei campioni | ms | 29,642 → 29,630 | 0.981× [0.939, 1.002] | 30,758 → 31,280 | 1.037× [1.017, 1.046] | 23,561 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 23,315 → 23,312 | 0.997× [0.983, 1.025] | 24,864 → 25,075 | 1.012× [0.995, 1.023] | 33,778 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,442 → 22,260 | 0.990× [0.986, 1.003] | 24,458 → 24,176 | 0.990× [0.988, 0.998] | 33,567 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 24,041 → 23,931 | 0.997× [0.984, 1.017] | 25,413 → 25,675 | 1.010× [0.974, 1.023] | 33,998 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 135,625 → 137,875 | 1.040× [0.924, 1.144] | 196,084 → 208,167 | 1.092× [1.052, 1.115] | 43,125 |
| JOIN di tre tabelle · minimo dei campioni | µs | 117,750 → 105,958 | 0.919× [0.794, 1.011] | 185,709 → 196,583 | 1.068× [1.011, 1.082] | 38,292 |
| JOIN di tre tabelle · massimo dei campioni | µs | 173,666 → 170,625 | 0.987× [0.850, 1.172] | 263,750 → 257 | 0.940× [0.879, 1.087] | 57,458 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 95,625 → 96,083 | 1.031× [0.997, 1.056] | 124,042 → 127,667 | 1.029× [1.021, 1.039] | 137,250 |
| Funzione finestra di rango · minimo dei campioni | µs | 92,083 → 92,917 | 1.022× [0.973, 1.049] | 118,708 → 120,250 | 1.012× [1.001, 1.013] | 112 |
| Funzione finestra di rango · massimo dei campioni | µs | 100,458 → 104,417 | 1.084× [1.028, 1.088] | 129,542 → 132,416 | 1.022× [1.008, 1.031] | 146 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,391 → 9,391 | 1.000× [1.000, 1.000] | 20,078 → 20,078 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 9,391 → 9,391 | 1.000× [1.000, 1.000] | 20,078 → 20,078 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,434 → 1,434 | 1.000× [1.000, 1.000] | 0,671 → 0,671 | 1.000× [1.000, 1.000] | 3,987 |
| Potenza media attribuita | W | 1,3785 → 1,3939 | 1.010× [0.989, 1.026] | 1,3704 → 1,3580 | 0.989× [0.984, 1.007] | 1,3800 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 17 → 15 | 0.882× [0.536, 1.000] | 15 → 15 | 1.000× [1.000, 1.333] | 6 |
| CPU di sistema | ms | 29,620 → 28,718 | 0.970× [0.815, 1.163] | 29,133 → 31,425 | 1.125× [0.992, 1.133] | 11,701 |
| CPU totale | ms | 218,594 → 216,319 | 0.989× [0.970, 1.028] | 229,572 → 233,693 | 1.024× [0.994, 1.027] | 233,512 |
| CPU utente | ms | 187,463 → 187,477 | 0.999× [0.992, 1.011] | 200,794 → 202,223 | 1.008× [0.995, 1.014] | 221,811 |
| Occupazione CPU del processo | % | 98,70 → 98,69 | 1.000× [1.000, 1.000] | 98,73 → 98,72 | 1.000× [0.999, 1.000] | 99,46 |
| RSS corrente a fine telemetria | MiB | 35,859 → 35,844 | 1.003× [0.998, 1.264] | 28,781 → 36,328 | 1.259× [1.002, 1.262] | 26,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 13,465 → 13,465 | 1.000× [1.000, 1.000] | 13,465 → 13,465 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 60,807 → 61,426 | 1.011× [0.973, 1.031] | 57,919 → 56,886 | 0.976× [0.973, 1.006] | 20,363 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 305,250 → 306,235 | 0.999× [0.995, 1.017] | 318,580 → 321,395 | 1.009× [1.001, 1.016] | 324,102 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.722 → 1.716 | 1.002× [0.996, 1.739] | 982 → 1.714 | 1.745× [0.996, 1.745] | 1.175 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 36,859 → 36,891 | 1.000× [1.000, 1.301] | 28,781 → 37,312 | 1.296× [1.003, 1.299] | 26,578 |
| Intervallo wall della telemetria | ms | 221,436 → 219,204 | 0.989× [0.970, 1.028] | 232,476 → 236,699 | 1.025× [0.994, 1.027] | 234,795 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 20,000 → 16,961 | 0.898× [0.830, 1.047] | 0 |
| Commit in preparazione | ms | 18,762 → 18,594 | 0.991× [0.985, 1.334] | 18,487 → 20,025 | 1.083× [1.052, 1.105] | 9,786 |
| Caricamento in preparazione | ms | 2,313 → 2,545 | 1.143× [1.066, 1.250] | 2,501 → 2,351 | 0.952× [0.805, 1.019] | 1,422 |
| Preparazione | ms | 48,034 → 47,878 | 0.987× [0.976, 1.226] | 68,912 → 69,715 | 1.050× [0.989, 1.167] | 21,540 |
| Apertura e schema in preparazione | ms | 26,885 → 26,730 | 0.972× [0.958, 1.169] | 26,377 → 26,710 | 1.221× [0.907, 1.521] | 9,725 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 3.210,18 → 3.132,99 | 0.981× [0.958, 1.001] | 3.211,93 → 3.159,92 | 0.984× [0.981, 1.035] | 16.167,94 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.680,93 → 2.633,49 | 0.986× [0.951, 0.991] | 2.657,32 → 2.647,27 | 0.994× [0.991, 1.049] | 8.130,86 |
| Chiave TEXT presente · frequenza di servizio | op/s | 31.713,24 → 32.201,85 | 0.993× [0.972, 1.039] | 31.624,25 → 32.523,39 | 1.028× [0.957, 1.050] | 149.011,53 |
| Chiave TEXT assente · frequenza di servizio | op/s | 61.725,31 → 60.590,93 | 0.950× [0.913, 1.064] | 59.108,92 → 60.485,53 | 1.021× [0.959, 1.049] | 217.589,03 |
| Intervallo TEXT · frequenza di servizio | op/s | 3.009,68 → 14.170,91 | 4.628× [4.554, 4.754] | 2.993,47 → 14.312,29 | 4.781× [4.579, 4.862] | 56.674,47 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 67,37 → 67,44 | 0.971× [0.882, 1.213] | 58,86 → 77,55 | 1.024× [1.000, 1.318] | 79,35 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 338,64 → 315,24 | 1.001× [0.897, 1.024] | 316,52 → 329,17 | 1.039× [1.010, 1.040] | 42.010,22 |
| UPDATE TEXT · frequenza di servizio | op/s | 56,19 → 55,21 | 0.976× [0.885, 1.177] | 49,63 → 62,76 | 1.027× [1.002, 1.265] | 79,19 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 306,542 → 305,500 | 0.994× [0.988, 1.010] | 304,312 → 306,646 | 1.006× [0.983, 1.008] | 59,354 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 352,375 → 373,792 | 1.195× [1.005, 1.198] | 354,375 → 357,417 | 1.013× [0.818, 1.083] | 73,958 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 423,417 → 434,708 | 1.061× [1.003, 1.386] | 425,041 → 432,375 | 1.019× [0.977, 1.020] | 90,291 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 301,667 → 301 | 0.996× [0.989, 0.998] | 299,250 → 297,625 | 0.987× [0.979, 1.006] | 54,334 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 426,833 → 454,375 | 1.065× [1.013, 1.516] | 442,541 → 439,292 | 0.989× [0.978, 1.027] | 101,292 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 367,583 → 365,646 | 0.995× [0.995, 1.014] | 367,021 → 366,500 | 0.994× [0.966, 0.999] | 114,375 |
| LIKE TEXT non indicizzato · P95 | µs | 424,334 → 445,625 | 1.067× [1.040, 1.207] | 428,542 → 439,125 | 1.025× [0.834, 1.049] | 145,250 |
| LIKE TEXT non indicizzato · P99 | µs | 520,250 → 531,750 | 1.030× [1.014, 1.416] | 523,459 → 515,375 | 0.975× [0.931, 1.025] | 197,958 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 361,084 → 359,083 | 0.994× [0.994, 0.998] | 362,875 → 355,708 | 0.979× [0.965, 0.990] | 110,917 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 524,084 → 547,416 | 1.032× [0.997, 1.420] | 533,250 → 539,542 | 1.010× [1.009, 1.048] | 222,625 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 29,292 → 28,625 | 0.982× [0.937, 0.989] | 29,146 → 28,584 | 0.981× [0.942, 1.042] | 6 |
| Chiave TEXT presente · P95 | µs | 33,791 → 34,125 | 1.078× [1.000, 1.079] | 35,167 → 33,834 | 0.961× [0.824, 1.140] | 8,708 |
| Chiave TEXT presente · P99 | µs | 45,208 → 50,417 | 1.216× [0.910, 1.273] | 49,084 → 49,500 | 1.114× [0.866, 1.219] | 12,542 |
| Chiave TEXT presente · minimo dei campioni | µs | 28,583 → 28,292 | 0.990× [0.977, 0.997] | 28,458 → 28 | 0.982× [0.980, 0.991] | 5,417 |
| Chiave TEXT presente · massimo dei campioni | µs | 167,500 → 169,875 | 1.145× [0.983, 1.419] | 170,958 → 171,583 | 1.042× [0.763, 1.407] | 40,333 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 11,396 → 11,250 | 0.991× [0.943, 1.000] | 11,458 → 11,188 | 0.976× [0.942, 1.047] | 4,250 |
| Chiave TEXT assente · P95 | µs | 13,458 → 14,417 | 1.129× [1.068, 1.195] | 14 → 13,333 | 0.949× [0.844, 1.096] | 5,709 |
| Chiave TEXT assente · P99 | µs | 18,333 → 18,583 | 1.043× [0.928, 1.152] | 20,750 → 17,750 | 0.855× [0.714, 1.084] | 7,417 |
| Chiave TEXT assente · minimo dei campioni | µs | 11,083 → 11 | 0.996× [0.989, 0.996] | 11,125 → 11 | 0.989× [0.970, 1.000] | 4,083 |
| Chiave TEXT assente · massimo dei campioni | µs | 456,834 → 493,291 | 1.174× [0.887, 1.321] | 498,500 → 479,500 | 1.031× [0.962, 1.042] | 13,292 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 326,646 → 70,626 | 0.217× [0.200, 0.220] | 325,583 → 66,708 | 0.205× [0.198, 0.217] | 16,334 |
| Intervallo TEXT · P95 | µs | 372,917 → 82,750 | 0.248× [0.211, 0.253] | 378,292 → 80,458 | 0.214× [0.180, 0.222] | 23,791 |
| Intervallo TEXT · P99 | µs | 453,041 → 106,417 | 0.270× [0.231, 0.300] | 462 → 106,292 | 0.230× [0.193, 0.267] | 28,459 |
| Intervallo TEXT · minimo dei campioni | µs | 319,250 → 63,833 | 0.200× [0.199, 0.202] | 319,916 → 63,625 | 0.199× [0.198, 0.200] | 15,250 |
| Intervallo TEXT · massimo dei campioni | µs | 470 → 106,750 | 0.275× [0.218, 0.296] | 481,917 → 122,792 | 0.246× [0.234, 0.261] | 44,750 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 18,787 → 18,892 | 1.009× [0.765, 1.229] | 19,953 → 14,664 | 0.938× [0.730, 0.999] | 11,979 |
| UPDATE TEXT · P95 | ms | 21,841 → 21,847 | 1.001× [0.865, 1.124] | 21,903 → 21,687 | 0.990× [0.924, 1.004] | 16,036 |
| UPDATE TEXT · P99 | ms | 25,086 → 23,686 | 0.914× [0.862, 1.408] | 24,146 → 26,629 | 0.863× [0.856, 1.125] | 18,935 |
| UPDATE TEXT · minimo dei campioni | ms | 12,012 → 12,090 | 1.002× [1.000, 1.015] | 17,883 → 12,164 | 0.998× [0.653, 1.035] | 6,882 |
| UPDATE TEXT · massimo dei campioni | ms | 32,955 → 31,983 | 0.918× [0.887, 1.241] | 25,839 → 32,050 | 1.202× [0.989, 1.297] | 20,836 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 16,324 → 16,317 | 1.005× [0.688, 1.355] | 16,827 → 11,537 | 0.934× [0.684, 0.995] | 11,954 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 18,110 → 17,810 | 0.983× [0.930, 1.128] | 18,094 → 18,425 | 1.017× [0.992, 1.018] | 16,018 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 23,456 → 21,193 | 0.904× [0.803, 1.395] | 20,412 → 24,429 | 0.950× [0.805, 1.259] | 18,909 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 9,789 → 9,766 | 0.989× [0.987, 1.001] | 15,974 → 9,836 | 1.011× [0.614, 1.017] | 6,867 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 28,355 → 29,673 | 0.926× [0.899, 1.356] | 23,386 → 28,880 | 1.226× [1.041, 1.360] | 20,815 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,777 → 3,162 | 1.062× [1.008, 1.158] | 2,894 → 2,989 | 1.015× [0.974, 1.048] | 0,023 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,952 → 4,961 | 1.010× [0.992, 1.032] | 4,894 → 4,467 | 0.922× [0.913, 1.003] | 0,033 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,116 → 5,278 | 1.032× [0.985, 1.097] | 5,073 → 4,825 | 0.939× [0.939, 0.952] | 0,043 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,475 → 1,439 | 0.974× [0.973, 0.988] | 1,437 → 1,421 | 1.010× [0.963, 1.027] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,406 → 5,505 | 1.030× [1.018, 1.049] | 5,489 → 5,018 | 0.914× [0.887, 1.178] | 0,050 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,516 → 10,516 | 0.991× [0.988, 1.085] | 11,047 → 11,047 | 1.009× [0.983, 1.034] | 0,266 |
| File principale | MiB | 9,859 → 9,859 | 1.000× [1.000, 1.000] | 10,484 → 10,484 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,160 → 4,160 | 1.000× [1.000, 1.000] | 3,963 → 3,963 | 1.000× [1.000, 1.004] | 14,113 |
| Potenza media attribuita | W | 0,1273 → 0,1033 | 0.822× [0.719, 0.966] | 0,1135 → 0,1190 | 0.900× [0.874, 1.048] | 0,0315 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.877 → 1.844 | 0.982× [0.961, 1.099] | 1.863 → 1.865 | 0.991× [0.976, 1.069] | 1.376 |
| CPU di sistema | ms | 213,664 → 223,701 | 1.051× [0.956, 1.067] | 226,940 → 213,494 | 0.991× [0.941, 0.991] | 57,897 |
| CPU totale | ms | 516,338 → 522,050 | 0.978× [0.924, 1.026] | 541,166 → 496,272 | 0.936× [0.917, 0.940] | 95,885 |
| CPU utente | ms | 302,674 → 288,786 | 0.925× [0.901, 0.997] | 314,226 → 282,778 | 0.900× [0.898, 0.904] | 37,988 |
| Occupazione CPU del processo | % | 27,05 → 27,28 | 0.963× [0.927, 1.092] | 25,49 → 29,12 | 0.973× [0.954, 1.158] | 7,39 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,688 | 0.992× [0.984, 1.018] | 10,188 → 9,906 | 0.972× [0.909, 1.035] | 7,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 41,016 → 41,016 | 1.000× [1.000, 1.000] | 41,551 → 41,551 | 1.000× [1.000, 1.004] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 21,484 → 21,430 | 0.985× [0.904, 1.182] | 19,385 → 24,487 | 1.040× [1.019, 1.263] | 2,253 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 242,988 → 198,550 | 0.817× [0.796, 0.834] | 239,697 → 202,724 | 0.861× [0.830, 0.866] | 40,859 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 76 → 72 | 0.840× [0.783, 1.000] | 81 → 77 | 1.185× [0.569, 1.328] | 43 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,750 → 9,688 | 0.992× [0.984, 1.018] | 10,188 → 9,906 | 0.972× [0.909, 1.035] | 7,844 |
| Intervallo wall della telemetria | s | 1,909 → 1,914 | 1.015× [0.846, 1.106] | 2,143 → 1,697 | 0.962× [0.792, 0.985] | 1,297 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 37,990 → 38,976 | 1.002× [0.977, 1.026] | 0 |
| Commit in preparazione | ms | 29,674 → 28,937 | 0.929× [0.733, 0.975] | 28,090 → 28,647 | 1.028× [0.991, 1.032] | 15,706 |
| Caricamento in preparazione | ms | 13,758 → 12,937 | 0.940× [0.908, 0.976] | 11,918 → 11,996 | 1.013× [1.007, 1.024] | 11,368 |
| Preparazione | ms | 67,095 → 65,414 | 0.911× [0.772, 0.975] | 102,582 → 102,151 | 0.996× [0.994, 1.039] | 37,314 |
| Apertura e schema in preparazione | ms | 23,509 → 22,899 | 0.875× [0.742, 0.974] | 23,306 → 23,006 | 1.011× [0.937, 1.092] | 10,218 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 341,21 → 339,07 | 0.993× [0.990, 0.995] | 335,89 → 342,69 | 1.003× [1.001, 1.022] | 1.992,32 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 279,39 → 280,84 | 0.992× [0.983, 1.021] | 281,85 → 280,91 | 1.000× [0.997, 1.008] | 1.018,50 |
| Chiave TEXT presente · frequenza di servizio | op/s | 27.403,45 → 26.996,67 | 1.004× [0.961, 1.028] | 28.122,87 → 28.154,06 | 1.000× [0.989, 1.001] | 118.342,50 |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.644,93 → 5.432,63 | 0.972× [0.942, 0.988] | 5.595,06 → 5.530,53 | 0.994× [0.971, 0.995] | 204.779,55 |
| Intervallo TEXT · frequenza di servizio | op/s | 331,16 → 13.802,22 | 41.661× [41.485, 43.112] | 325,38 → 13.988,83 | 42.725× [42.714, 43.324] | 53.889,91 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 63,08 → 60,83 | 0.979× [0.947, 1.003] | 58,42 → 62,22 | 1.032× [1.016, 1.065] | 83,59 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 92,83 → 90,39 | 0.980× [0.973, 1.015] | 93,05 → 92,39 | 0.992× [0.986, 1.010] | 96.520,44 |
| UPDATE TEXT · frequenza di servizio | op/s | 37,60 → 36,36 | 0.991× [0.960, 0.993] | 35,97 → 37,25 | 1.014× [1.013, 1.036] | 83,51 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | ms | 2,928 → 2,952 | 1.008× [1.008, 1.010] | 2,979 → 2,919 | 0.995× [0.977, 1.000] | 0,503 |
| Uguaglianza TEXT non indicizzata · P95 | ms | 2,968 → 2,998 | 1.017× [1.009, 1.020] | 2,998 → 2,963 | 0.998× [0.977, 1.011] | 0,517 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 2,904 → 2,902 | 0.999× [0.993, 1.001] | 2,935 → 2,877 | 0.989× [0.975, 0.991] | 0,454 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 2,993 → 3,030 | 1.019× [0.990, 1.019] | 3,000 → 3,012 | 1.004× [0.999, 1.011] | 0,626 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 3,590 → 3,547 | 1.003× [0.972, 1.015] | 3,540 → 3,561 | 1.004× [0.991, 1.006] | 0,974 |
| LIKE TEXT non indicizzato · P95 | ms | 3,640 → 3,625 | 1.007× [0.966, 1.030] | 3,570 → 3,588 | 1.004× [0.996, 1.005] | 1,006 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,512 → 3,512 | 1.011× [0.988, 1.019] | 3,526 → 3,503 | 0.988× [0.987, 0.993] | 0,954 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 3,685 → 3,690 | 1.007× [0.996, 1.033] | 3,620 → 3,677 | 1.017× [1.016, 1.028] | 1,106 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 30,708 → 31,896 | 1.034× [1.013, 1.083] | 30,958 → 31,042 | 1.012× [1.003, 1.013] | 7,208 |
| Chiave TEXT presente · P95 | µs | 35,125 → 37,625 | 1.046× [0.981, 1.071] | 35,125 → 35,250 | 0.987× [0.965, 1.078] | 10,542 |
| Chiave TEXT presente · minimo dei campioni | µs | 27,291 → 29,791 | 1.088× [1.009, 1.098] | 27,292 → 27,584 | 1.011× [1.008, 1.012] | 6,708 |
| Chiave TEXT presente · massimo dei campioni | µs | 146 → 131,458 | 0.910× [0.733, 1.023] | 129,291 → 122,292 | 0.978× [0.908, 0.981] | 25,709 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 12,917 → 13,396 | 1.037× [1.003, 1.041] | 13,042 → 13,020 | 1.006× [0.982, 1.018] | 4,666 |
| Chiave TEXT assente · P95 | µs | 14,750 → 15,208 | 0.963× [0.963, 1.068] | 15,167 → 14,917 | 0.945× [0.857, 1.032] | 5,667 |
| Chiave TEXT assente · minimo dei campioni | µs | 12,666 → 12,833 | 1.013× [0.997, 1.013] | 12,916 → 12,584 | 0.974× [0.968, 1.007] | 4,333 |
| Chiave TEXT assente · massimo dei campioni | ms | 3,296 → 3,427 | 1.028× [1.013, 1.065] | 3,324 → 3,360 | 1.008× [1.006, 1.032] | 0,008 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | ms | 3,023 → 0,071 | 0.023× [0.023, 0.024] | 3,077 → 0,071 | 0.023× [0.023, 0.023] | 0,018 |
| Intervallo TEXT · P95 | ms | 3,067 → 0,081 | 0.026× [0.025, 0.027] | 3,111 → 0,082 | 0.026× [0.026, 0.027] | 0,020 |
| Intervallo TEXT · minimo dei campioni | ms | 2,974 → 0,041 | 0.014× [0.014, 0.015] | 3,015 → 0,040 | 0.014× [0.013, 0.014] | 0,016 |
| Intervallo TEXT · massimo dei campioni | ms | 3,102 → 0,100 | 0.032× [0.031, 0.033] | 3,122 → 0,098 | 0.031× [0.029, 0.033] | 0,035 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 27,062 → 27,834 | 0.997× [0.995, 1.033] | 27,047 → 26,512 | 0.965× [0.961, 0.980] | 11,987 |
| UPDATE TEXT · P95 | ms | 27,973 → 29,373 | 1.050× [0.996, 1.091] | 28,948 → 30,825 | 0.995× [0.963, 1.208] | 12,027 |
| UPDATE TEXT · minimo dei campioni | ms | 22,745 → 24,912 | 1.095× [0.958, 1.347] | 24,942 → 23,732 | 0.999× [0.951, 1.250] | 11,051 |
| UPDATE TEXT · massimo dei campioni | ms | 28,899 → 29,522 | 1.000× [0.953, 1.141] | 39,216 → 40,912 | 1.021× [0.904, 1.053] | 12,075 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 16,470 → 16,553 | 0.992× [0.970, 1.012] | 16,400 → 15,817 | 0.953× [0.939, 0.964] | 11,977 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 17,536 → 18,150 | 1.035× [1.001, 1.092] | 18,081 → 20,162 | 0.989× [0.947, 1.325] | 12,002 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,698 → 14,361 | 1.228× [0.970, 2.127] | 14,268 → 12,748 | 1.007× [0.893, 1.595] | 11,044 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 18,207 → 18,246 | 0.991× [0.939, 1.165] | 28,838 → 29,998 | 1.017× [0.862, 1.063] | 12,067 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,731 → 10,864 | 1.010× [0.986, 1.035] | 10,693 → 10,838 | 1.003× [0.991, 1.016] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,317 → 11,338 | 0.982× [0.970, 1.021] | 11,120 → 11,026 | 1.006× [0.992, 1.008] | 0,021 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,374 → 10,640 | 1.028× [0.992, 1.040] | 10,512 → 10,562 | 1.003× [1.001, 1.018] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,497 → 11,742 | 1.021× [0.966, 1.221] | 11,320 → 11,114 | 0.998× [0.982, 1.022] | 0,030 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,641 → 4,641 | 1.000× [1.000, 1.000] | 9,828 → 9,828 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,641 → 4,641 | 1.000× [1.000, 1.000] | 9,828 → 9,828 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,788 → 8,788 | 1.000× [1.000, 1.000] | 4,669 → 4,669 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,7588 → 0,6880 | 0.920× [0.907, 0.934] | 0,7515 → 0,7202 | 0.953× [0.937, 0.958] | 0,1980 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 437 → 435 | 0.979× [0.973, 1.011] | 429 → 436 | 1.000× [0.982, 1.037] | 242 |
| CPU di sistema | ms | 73,397 → 71,485 | 0.971× [0.953, 1.026] | 74,075 → 72,702 | 0.980× [0.950, 0.993] | 6,760 |
| CPU totale | ms | 438,771 → 382,366 | 0.871× [0.854, 0.885] | 452,188 → 390,993 | 0.873× [0.861, 0.874] | 54,573 |
| CPU utente | ms | 366,202 → 310,881 | 0.851× [0.835, 0.857] | 377,447 → 320,612 | 0.850× [0.844, 0.853] | 47,663 |
| Occupazione CPU del processo | % | 59,09 → 54,62 | 0.925× [0.915, 0.951] | 58,31 → 56,78 | 0.960× [0.944, 0.974] | 18,94 |
| RSS corrente a fine telemetria | MiB | 18,312 → 18,297 | 0.997× [0.990, 0.999] | 18,328 → 18,422 | 1.009× [0.982, 1.010] | 12,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 40,781 → 40,781 | 1.000× [1.000, 1.000] | 45,883 → 45,883 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 54,942 → 58,148 | 1.074× [1.050, 1.083] | 59,948 → 66,753 | 1.098× [1.097, 1.115] | 1,899 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 560,069 → 482,511 | 0.863× [0.850, 0.870] | 577,886 → 495,115 | 0.859× [0.854, 0.868] | 56,760 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 230 → 217 | 0.943× [0.919, 0.949] | 218 → 214 | 1.014× [0.891, 1.028] | 225 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,312 → 18,297 | 0.997× [0.990, 0.999] | 18,328 → 18,422 | 1.009× [0.982, 1.010] | 12,891 |
| Intervallo wall della telemetria | ms | 742,254 → 701,332 | 0.931× [0.923, 0.952] | 765,375 → 687,348 | 0.911× [0.897, 0.912] | 287,950 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 102,707 → 105,286 | 1.025× [1.025, 1.025] | 102,163 → 105,840 | 1.036× [1.036, 1.036] | 78,789 |
| Consolidamento | ms | 0 → 0 | — | 147,972 → 149,001 | 1.007× [1.007, 1.007] | 0 |
| Caricamento SQL | ms | 28,676 → 28,193 | 0.983× [0.983, 0.983] | 29,354 → 28,596 | 0.974× [0.974, 0.974] | 101,628 |
| Durata totale del caricamento | ms | 154,965 → 157,106 | 1.014× [1.014, 1.014] | 304,947 → 306,466 | 1.005× [1.005, 1.005] | 189,848 |
| Lettura del payload logico | GiB/s | 0,851 → 2,264 | 2.660× [2.660, 2.660] | 0,882 → 2,233 | 2.533× [2.533, 2.533] | 2,716 |
| Lettura logica con aperture e verifica | GiB/s | 0,754 → 1,842 | 2.444× [2.444, 2.444] | 0,732 → 1,834 | 2.507× [2.507, 2.507] | 2,171 |
| Scansione e materializzazione | ms | 36,714 → 13,803 | 0.376× [0.376, 0.376] | 35,443 → 13,993 | 0.395× [0.395, 0.395] | 11,507 |
| Aperture durante scansione | ms | 1,943 → 0,316 | 0.163× [0.163, 0.163] | 4,496 → 0,320 | 0.071× [0.071, 0.071] | 0,516 |
| Durata totale della scansione | ms | 41,465 → 16,968 | 0.409× [0.409, 0.409] | 42,720 → 17,041 | 0.399× [0.399, 0.399] | 14,396 |
| Preparazione | ms | 23,498 → 23,554 | 1.002× [1.002, 1.002] | 25,383 → 22,957 | 0.904× [0.904, 0.904] | 9,021 |
| Verifica dei risultati | ms | 2,742 → 2,762 | 1.007× [1.007, 1.007] | 2,709 → 2,643 | 0.976× [0.976, 0.976] | 2,032 |
| Durata totale del carico | ms | 196,431 → 174,074 | 0.886× [0.886, 0.886] | 347,667 → 323,507 | 0.931× [0.931, 0.931] | 204,244 |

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
| Scrittura attribuita per byte del file principale finale | × | 4,589 → 3,793 | 0.827× [0.827, 0.827] | 4,195 → 3,796 | 0.905× [0.905, 0.905] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 4,767 | 0.827× [0.827, 0.827] | 10,527 → 9,527 | 0.905× [0.905, 0.905] | 2,035 |
| Potenza media attribuita | W | 0,5780 → 0,5390 | 0.933× [0.933, 0.933] | 0,5685 → 0,5493 | 0.966× [0.966, 0.966] | 1,1259 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 57 → 53 | 0.930× [0.930, 0.930] | 247 → 241 | 0.976× [0.976, 0.976] | 32 |
| CPU totale per riga logica del carico | ns/riga | 572.882,81 → 488.109,38 | 0.852× [0.852, 0.852] | 1.024.015,62 → 943.449,22 | 0.921× [0.921, 0.921] | 698.820,31 |
| CPU di sistema | ms | 94,700 → 80,419 | 0.849× [0.849, 0.849] | 173,169 → 158,816 | 0.917× [0.917, 0.917] | 155,990 |
| CPU totale | ms | 146,658 → 124,956 | 0.852× [0.852, 0.852] | 262,148 → 241,523 | 0.921× [0.921, 0.921] | 178,898 |
| CPU utente | ms | 51,958 → 44,537 | 0.857× [0.857, 0.857] | 88,979 → 82,707 | 0.930× [0.930, 0.930] | 22,908 |
| Occupazione CPU del processo | % | 74,66 → 71,78 | 0.961× [0.961, 0.961] | 75,40 → 74,66 | 0.990× [0.990, 0.990] | 87,59 |
| RSS corrente a fine telemetria | MiB | 53,391 → 55,469 | 1.039× [1.039, 1.039] | 53,516 → 55,703 | 1.041× [1.041, 1.041] | 45,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 184,555 → 152,547 | 0.827× [0.827, 0.827] | 336,879 → 304,871 | 0.905× [0.905, 0.905] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 939,542 → 876,331 | 0.933× [0.933, 0.933] | 968,969 → 942,394 | 0.973× [0.973, 0.973] | 318,896 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,633 → 3,002 | 0.826× [0.826, 0.826] | 6,325 → 5,686 | 0.899× [0.899, 0.899] | 7,359 |
| Energia attribuita | mJ | 113,535 → 93,828 | 0.826× [0.826, 0.826] | 197,642 → 177,701 | 0.899× [0.899, 0.899] | 229,962 |
| Energia attribuita per riga logica del carico | nJ/riga | 443.495,67 → 366.514,20 | 0.826× [0.826, 0.826] | 772.040,81 → 694.143,06 | 0.899× [0.899, 0.899] | 898.288,85 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.068 → 3.201 | 1.043× [1.043, 1.043] | 3.076 → 3.216 | 1.046× [1.046, 1.046] | 2.563 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 53,391 → 55,469 | 1.039× [1.039, 1.039] | 53,516 → 55,703 | 1.041× [1.041, 1.041] | 45,359 |
| Intervallo wall della telemetria | ms | 196,431 → 174,074 | 0.886× [0.886, 0.886] | 347,667 → 323,507 | 0.931× [0.931, 0.931] | 204,244 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,464 → 3,469 | 1.001× [1.001, 1.001] | 5,574 → 6,410 | 1.150× [1.150, 1.150] | 3,131 |
| Consolidamento | s | 0 → 0 | — | 7,142 → 7,881 | 1.103× [1.103, 1.103] | 0 |
| Caricamento SQL | s | 0,917 → 0,913 | 0.996× [0.996, 0.996] | 0,911 → 0,912 | 1.002× [1.002, 1.002] | 3,321 |
| Durata totale del caricamento | s | 5,179 → 5,183 | 1.001× [1.001, 1.001] | 14,605 → 16,287 | 1.115× [1.115, 1.115] | 6,776 |
| Lettura del payload logico | GiB/s | 0,984 → 2,872 | 2.919× [2.919, 2.919] | 0,343 → 0,803 | 2.338× [2.338, 2.338] | 3,060 |
| Lettura logica con aperture e verifica | GiB/s | 0,800 → 2,217 | 2.772× [2.772, 2.772] | 0,300 → 0,731 | 2.437× [2.437, 2.437] | 2,220 |
| Scansione e materializzazione | s | 1,016 → 0,348 | 0.343× [0.343, 0.343] | 2,912 → 1,246 | 0.428× [0.428, 0.428] | 0,327 |
| Aperture durante scansione | ms | 148,152 → 9,043 | 0.061× [0.061, 0.061] | 329,594 → 31,580 | 0.096× [0.096, 0.096] | 18,150 |
| Durata totale della scansione | s | 1,250 → 0,451 | 0.361× [0.361, 0.361] | 3,333 → 1,368 | 0.410× [0.410, 0.410] | 0,450 |
| Preparazione | s | 0,796 → 0,799 | 1.003× [1.003, 1.003] | 0,976 → 1,082 | 1.109× [1.109, 1.109] | 0,308 |
| Verifica dei risultati | ms | 84,174 → 91,436 | 1.086× [1.086, 1.086] | 89,468 → 87,853 | 0.982× [0.982, 0.982] | 93,273 |
| Durata totale del carico | s | 6,430 → 5,634 | 0.876× [0.876, 0.876] | 17,938 → 17,655 | 0.984× [0.984, 0.984] | 7,226 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 2,510 → 2,510 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,589 → 3,793 | 0.827× [0.827, 0.827] | 4,191 → 3,796 | 0.906× [0.906, 0.906] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 5,767 → 4,767 | 0.827× [0.827, 0.827] | 10,517 → 9,527 | 0.906× [0.906, 0.906] | 2,035 |
| Potenza media attribuita | W | 0,5379 → 0,5195 | 0.966× [0.966, 0.966] | 0,3561 → 0,3227 | 0.906× [0.906, 0.906] | 0,9909 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.041 → 1.750 | 0.857× [0.857, 0.857] | 30.560 → 18.939 | 0.620× [0.620, 0.620] | 1.165 |
| CPU totale per riga logica del carico | ns/riga | 556.032,10 → 470.163,45 | 0.846× [0.846, 0.846] | 1.040.560,42 → 930.657,96 | 0.894× [0.894, 0.894] | 714.855,35 |
| CPU di sistema | s | 2,922 → 2,443 | 0.836× [0.836, 0.836] | 5,665 → 5,003 | 0.883× [0.883, 0.883] | 5,110 |
| CPU totale | s | 4,555 → 3,852 | 0.846× [0.846, 0.846] | 8,524 → 7,624 | 0.894× [0.894, 0.894] | 5,856 |
| CPU utente | s | 1,633 → 1,409 | 0.862× [0.862, 0.862] | 2,859 → 2,621 | 0.917× [0.917, 0.917] | 0,746 |
| Occupazione CPU del processo | % | 70,84 → 68,36 | 0.965× [0.965, 0.965] | 47,52 → 43,18 | 0.909× [0.909, 0.909] | 81,04 |
| RSS corrente a fine telemetria | MiB | 54,250 → 56,281 | 1.037× [1.037, 1.037] | 55,203 → 56,391 | 1.022× [1.022, 1.022] | 45,656 |
| Byte letti attribuiti dal sistema | MiB | 0,195 → 0 | 0.000× [0.000, 0.000] | 682,898 → 564,117 | 0.826× [0.826, 0.826] | 0,047 |
| Velocità di lettura attribuita | MiB/s | 0,030 → 0 | 0.000× [0.000, 0.000] | 38,070 → 31,952 | 0.839× [0.839, 0.839] | 0,006 |
| Byte scritti attribuiti dal sistema | GiB | 5,767 → 4,767 | 0.827× [0.827, 0.827] | 10,517 → 9,527 | 0.906× [0.906, 0.906] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 918,487 → 866,384 | 0.943× [0.943, 0.943] | 600,374 → 552,581 | 0.920× [0.920, 0.920] | 288,432 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,458 → 2,927 | 0.846× [0.846, 0.846] | 6,388 → 5,698 | 0.892× [0.892, 0.892] | 7,160 |
| Energia attribuita | J | 3,458 → 2,927 | 0.846× [0.846, 0.846] | 6,388 → 5,698 | 0.892× [0.892, 0.892] | 7,160 |
| Energia attribuita per riga logica del carico | nJ/riga | 422.164,48 → 357.320,41 | 0.846× [0.846, 0.846] | 779.754,43 → 695.512,07 | 0.892× [0.892, 0.892] | 874.039,25 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.123 → 3.253 | 1.042× [1.042, 1.042] | 3.184 → 3.260 | 1.024× [1.024, 1.024] | 2.862 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 84 | 84.000× [84.000, 84.000] | 10 |
| Picco RSS del processo a fine telemetria | MiB | 54,250 → 56,281 | 1.037× [1.037, 1.037] | 55,203 → 56,391 | 1.022× [1.022, 1.022] | 45,672 |
| Intervallo wall della telemetria | s | 6,430 → 5,634 | 0.876× [0.876, 0.876] | 17,938 → 17,655 | 0.984× [0.984, 0.984] | 7,226 |
