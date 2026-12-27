# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `d973c77872e37b33c91cf4a1df7c26ce1989d955`. Manifesto candidato `7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le misure storiche complete sono nello snapshot pubblico `b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`. Il [record della campagna](README.md) riporta i comandi di recupero.

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 321.496,57 → 451.204,78 | 1.402× [1.387, 1.450] | 273.986,05 → 363.964,85 | 1.314× [1.250, 1.358] | 369.613,98 |
| Lettura completata · P50 | µs | 32,604 → 18,250 | 0.560× [0.559, 0.560] | 39,208 → 24,625 | 0.628× [0.628, 0.637] | 15,125 |
| Lettura completata · P99 | µs | 67,666 → 59,125 | 0.844× [0.810, 0.894] | 102,458 → 86 | 0.850× [0.839, 1.060] | 84,833 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 740,18 → 704,96 | 0.956× [0.943, 0.982] | 743,33 → 734,95 | 0.977× [0.917, 1.002] | 618,37 |
| Picco RSS del processo a fine telemetria | MiB | 10,453 → 10,891 | 1.045× [1.040, 1.046] | 12,484 → 13,047 | 1.042× [1.041, 1.045] | 8,203 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 91,26 → 84,02 | 0.961× [0.877, 1.022] | 84,31 → 82,76 | 0.956× [0.917, 1.008] | 247,88 |
| Operazioni completate, checkpoint finale incluso | op/s | 730,11 → 672,18 | 0.961× [0.877, 1.022] | 674,44 → 662,10 | 0.956× [0.917, 1.008] | 1.983,06 |
| Letture completate | op/s | 638,85 → 588,16 | 0.961× [0.877, 1.022] | 590,14 → 579,34 | 0.956× [0.917, 1.008] | 1.836,58 |
| Scrittura completata · P95 | ms | 12,936 → 14,243 | 1.084× [0.946, 1.395] | 13,085 → 14,841 | 1.153× [1.134, 1.169] | 4,444 |
| Lettura completata · P99 | µs | 591,833 → 471,292 | 0.821× [0.674, 1.255] | 643,500 → 444,500 | 0.702× [0.609, 0.844] | 141,958 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 11,47 → 10,83 | 0.993× [0.933, 1.168] | 12,66 → 11,34 | 0.837× [0.507, 0.968] | 10,50 |
| Picco RSS del processo a fine telemetria | MiB | 10,562 → 10,609 | 1.004× [1.000, 1.006] | 13,078 → 12,500 | 0.965× [0.956, 0.998] | 7,781 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 355.083,2 → 348.012,8 | 0.984× [0.979, 1.007] | 357.354,2 → 348.679,0 | 0.976× [0.972, 0.993] | 312.363,0 |
| Commit e checkpoint | ms | 586,487 → 603,752 | 1.029× [0.890, 1.048] | 586,723 → 598,985 | 1.021× [1.004, 1.031] | 114,562 |
| Righe durevoli | righe/s | 293.253,5 → 287.586,9 | 1.000× [0.974, 1.006] | 295.318,6 → 288.437,7 | 0.976× [0.972, 0.994] | 301.684,6 |
| Righe, tutte le fasi previste | righe/s | 293.253,5 → 287.586,9 | 1.000× [0.974, 1.006] | 207.493,4 → 204.314,1 | 0.985× [0.982, 0.990] | 301.684,6 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 259,734 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,883 → 5,883 | 1.000× [0.991, 1.007] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,734 → 14,734 | 1.000× [0.995, 1.004] | 15,219 → 15,281 | 1.004× [0.992, 1.007] | 11,875 |
| Riapertura | ms | 0,384 → 0,372 | 0.959× [0.947, 0.982] | 0,390 → 0,400 | 0.968× [0.949, 1.132] | 1,012 |
| SUM filtrata · prima chiamata | ms | 82,345 → 85,149 | 1.013× [0.996, 1.075] | 73,105 → 76,446 | 1.053× [0.958, 1.078] | 60,392 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 203,708 → 193,875 | 0.960× [0.871, 1.050] | 373,833 → 345,333 | 0.924× [0.893, 1.026] | 175,708 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,291 | 1.000× [0.786, 1.241] | 2,292 → 2,667 | 1.065× [0.945, 1.207] | 19,875 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 9,649 → 10,599 | 1.098× [0.997, 1.131] | 13,310 → 12,985 | 0.976× [0.970, 1.078] | 10,889 |
| Ordinamento non indicizzato · P50 | ms | 22,630 → 22,884 | 1.007× [1.007, 1.028] | 25,484 → 24,956 | 0.987× [0.979, 1.010] | 33,873 |
| JOIN e aggregazione · P50 | ms | 24,909 → 25,777 | 1.034× [1.022, 1.057] | 27,654 → 27,771 | 1.005× [1.000, 1.006] | 23,783 |
| JOIN di tre tabelle · P50 | µs | 105,792 → 101,583 | 0.872× [0.745, 1.031] | 195,500 → 123,334 | 0.631× [0.626, 0.645] | 45,458 |
| Funzione finestra di rango · P50 | µs | 95,416 → 95,167 | 0.997× [0.977, 1.079] | 122,625 → 121,333 | 0.989× [0.973, 0.993] | 126,083 |
| Picco RSS del processo a fine telemetria | MiB | 28,375 → 37,016 | 1.301× [1.006, 1.305] | 37,188 → 37,297 | 1.004× [1.001, 1.294] | 26,531 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,818 → 4,681 | 0.971× [0.971, 0.971] | 8,126 → 8,370 | 1.030× [1.030, 1.030] | 6,789 |
| Durata totale della scansione | ms | 433,547 → 441,472 | 1.018× [1.018, 1.018] | 401,669 → 417,645 | 1.040× [1.040, 1.040] | 389,073 |
| Lettura logica con aperture e verifica | GiB/s | 2,307 → 2,265 | 0.982× [0.982, 0.982] | 2,490 → 2,394 | 0.962× [0.962, 0.962] | 2,570 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 1,258 → 1,258 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,766 → 4,764 | 0.999× [0.999, 0.999] | 4,771 → 4,766 | 0.999× [0.999, 0.999] | 2,032 |
| Picco RSS del processo a fine telemetria | MiB | 56,328 → 56,203 | 0.998× [0.998, 0.998] | 56,641 → 56,188 | 0.992× [0.992, 0.992] | 46,438 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,919 → 2,898 | 0.993× [0.993, 0.993] | 2,914 → 2,894 | 0.993× [0.993, 0.993] | 7,291 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,584 |
| Operazioni completate (totale) | op/s | 73.779,64 → 141.296,65 | 1.911× [1.887, 1.949] | 54.572,59 → 81.524,33 | 1.503× [1.494, 1.504] | 246.134,20 |
| Letture completate | op/s | 73.779,64 → 141.296,65 | 1.911× [1.887, 1.949] | 54.572,59 → 81.524,33 | 1.503× [1.494, 1.504] | 246.134,20 |
| Lettura completata · frequenza di servizio | op/s | 74.988,28 → 145.686,32 | 1.937× [1.913, 1.974] | 55.262,80 → 83.033,82 | 1.510× [1.502, 1.512] | 260.018,06 |
| Preparazione | ms | 29,960 → 28,270 | 0.944× [0.886, 1.177] | 48,088 → 48,050 | 0.999× [0.962, 1.052] | 19,791 |
| Durata totale del carico | ms | 3,470 → 1,812 | 0.523× [0.513, 0.530] | 4,691 → 3,140 | 0.665× [0.665, 0.669] | 1,040 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 20,896 → 11,312 | 0.542× [0.527, 0.572] | 26,021 → 19,958 | 0.794× [0.766, 0.859] | 3,708 |
| Lettura completata · P95 | µs | 26,125 → 14 | 0.549× [0.520, 0.550] | 35,375 → 24,916 | 0.698× [0.691, 0.704] | 4,209 |
| Lettura completata · P99 | µs | 28,458 → 19,834 | 0.655× [0.645, 0.704] | 47,667 → 38,875 | 0.822× [0.731, 0.837] | 6,333 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [0.913, 1.000] | 0,916 → 0,875 | 0.955× [0.913, 1.000] | 3,541 |
| Lettura completata · massimo dei campioni | µs | 46,750 → 39,084 | 0.866× [0.763, 0.881] | 73,209 → 67,375 | 0.888× [0.885, 1.052] | 15,459 |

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
| Picco RSS | MiB | 9,266 → 9,359 | 1.010× [1.003, 1.014] | 10,391 → 10,469 | 1.008× [1.004, 1.011] | 6,844 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,2920 → 1,0563 | 0.831× [0.801, 0.841] | 1,2568 → 1,1052 | 0.878× [0.870, 0.892] | 1,3702 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 2 | 1.000× [1.000, 1.000] | 1 → 2 | 2.000× [1.000, 2.000] | 2 |
| CPU di sistema | µs | 513 → 403 | 0.791× [0.730, 0.828] | 429 → 332 | 0.739× [0.702, 0.776] | 330 |
| CPU totale | ms | 3,501 → 1,838 | 0.528× [0.518, 0.534] | 4,721 → 3,172 | 0.669× [0.666, 0.672] | 1,058 |
| CPU utente | ms | 2,986 → 1,436 | 0.482× [0.481, 0.486] | 4,289 → 2,840 | 0.662× [0.662, 0.662] | 0,732 |
| Occupazione CPU del processo | % | 100,56 → 101,51 | 1.009× [1.008, 1.010] | 100,64 → 100,99 | 1.004× [1.002, 1.005] | 102,73 |
| RSS corrente a fine telemetria | MiB | 9,172 → 9,281 | 1.012× [1.005, 1.015] | 10,297 → 10,375 | 1.008× [1.005, 1.011] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,433 → 1,891 | 0.427× [0.424, 0.440] | 5,940 → 3,466 | 0.584× [0.582, 0.594] | 1,421 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 15 → 17 | 1.133× [1.062, 1.308] | 22 → 24 | 1.045× [1.000, 1.091] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,266 → 9,359 | 1.010× [1.003, 1.014] | 10,391 → 10,469 | 1.008× [1.004, 1.011] | 6,844 |
| Intervallo wall della telemetria | ms | 3,470 → 1,812 | 0.523× [0.513, 0.530] | 4,691 → 3,140 | 0.665× [0.665, 0.669] | 1,040 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,125 |
| Operazioni completate (totale) | op/s | 134.858,07 → 246.252,47 | 1.814× [1.805, 1.856] | 103.826,75 → 157.532,40 | 1.517× [1.485, 1.530] | 326.305,03 |
| Letture completate | op/s | 134.858,07 → 246.252,47 | 1.814× [1.805, 1.856] | 103.826,75 → 157.532,40 | 1.517× [1.485, 1.530] | 326.305,03 |
| Lettura completata · frequenza di servizio | op/s | 68.691,79 → 128.295,30 | 1.860× [1.846, 1.891] | 52.757,05 → 80.113,62 | 1.523× [1.488, 1.545] | 176.387,38 |
| Preparazione | ms | 27,595 → 26,656 | 0.966× [0.965, 0.969] | 49,032 → 47,616 | 0.971× [0.920, 1.055] | 18,473 |
| Durata totale del carico | ms | 3,797 → 2,079 | 0.551× [0.539, 0.554] | 4,931 → 3,250 | 0.659× [0.654, 0.673] | 1,569 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 25,896 → 11,854 | 0.460× [0.450, 0.475] | 33,958 → 21,209 | 0.626× [0.610, 0.626] | 4,125 |
| Lettura completata · P95 | µs | 28,083 → 14,875 | 0.531× [0.521, 0.534] | 37 → 25,459 | 0.688× [0.671, 0.705] | 11,250 |
| Lettura completata · P99 | µs | 36,917 → 23,750 | 0.782× [0.624, 0.803] | 53,166 → 38,542 | 0.716× [0.696, 0.744] | 14,500 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [0.955, 1.046] | 0,916 → 0,875 | 0.955× [0.870, 1.048] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 89,584 → 83 | 0.916× [0.878, 0.927] | 121,916 → 110,709 | 0.908× [0.895, 0.910] | 28,042 |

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
| Picco RSS | MiB | 9,422 → 9,500 | 1.008× [1.008, 1.012] | 10,719 → 10,781 | 1.006× [1.001, 1.010] | 7,031 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 2,4371 → 1,9623 | 0.800× [0.797, 1.621] | 2,4329 → 2,1088 | 0.880× [0.857, 1.230] | 2,1682 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 5 → 6 | 1.200× [1.000, 1.500] | 4 → 4 | 1.000× [0.750, 1.400] | 116 |
| CPU di sistema | ms | 1,420 → 1,045 | 0.721× [0.716, 0.752] | 1,052 → 0,683 | 0.647× [0.609, 0.706] | 1,038 |
| CPU totale | ms | 7,576 → 4,109 | 0.541× [0.538, 0.548] | 9,829 → 6,516 | 0.661× [0.650, 0.676] | 2,889 |
| CPU utente | ms | 6,123 → 3,061 | 0.498× [0.497, 0.502] | 8,777 → 5,833 | 0.663× [0.655, 0.672] | 1,847 |
| Occupazione CPU del processo | % | 199,71 → 197,72 | 0.990× [0.981, 0.999] | 198,81 → 199,61 | 1.003× [0.994, 1.004] | 184,12 |
| RSS corrente a fine telemetria | MiB | 9,219 → 9,312 | 1.010× [1.010, 1.014] | 10,516 → 10,578 | 1.006× [1.001, 1.010] | 7 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,205 → 4,080 | 0.443× [0.439, 0.873] | 12,037 → 6,973 | 0.580× [0.560, 0.828] | 3,402 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 25 → 29 | 1.115× [1.080, 1.160] | 36 → 43 | 1.194× [1.079, 1.194] | 11 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,422 → 9,500 | 1.008× [1.008, 1.012] | 10,719 → 10,781 | 1.006× [1.001, 1.010] | 7,031 |
| Intervallo wall della telemetria | ms | 3,797 → 2,079 | 0.551× [0.539, 0.554] | 4,931 → 3,250 | 0.659× [0.654, 0.673] | 1,569 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,250 |
| Operazioni completate (totale) | op/s | 254.044,37 → 430.712,13 | 1.748× [1.677, 2.187] | 197.499,09 → 282.755,76 | 1.420× [1.214, 1.486] | 416.048,76 |
| Letture completate | op/s | 254.044,37 → 430.712,13 | 1.748× [1.677, 2.187] | 197.499,09 → 282.755,76 | 1.420× [1.214, 1.486] | 416.048,76 |
| Lettura completata · frequenza di servizio | op/s | 64.683,71 → 112.629,38 | 1.763× [1.721, 1.894] | 50.151,83 → 73.121,72 | 1.432× [1.373, 1.491] | 111.860,67 |
| Preparazione | ms | 26,910 → 30,086 | 1.064× [0.995, 1.126] | 45,517 → 44,289 | 0.950× [0.910, 1.057] | 21,197 |
| Durata totale del carico | ms | 4,031 → 2,377 | 0.572× [0.457, 0.596] | 5,185 → 3,622 | 0.704× [0.673, 0.823] | 2,461 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 27,146 → 13,500 | 0.498× [0.497, 0.534] | 34,896 → 21,688 | 0.621× [0.607, 0.632] | 6,917 |
| Lettura completata · P95 | µs | 29,209 → 16,958 | 0.540× [0.518, 0.636] | 39,500 → 27,792 | 0.741× [0.678, 0.931] | 20,625 |
| Lettura completata · P99 | µs | 39,583 → 32,042 | 0.815× [0.477, 0.822] | 71 → 61,834 | 0.886× [0.869, 0.893] | 27,250 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 1 | 1.091× [1.046, 1.174] | 0,958 → 0,958 | 1.044× [0.875, 1.046] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 110,209 → 95,375 | 0.872× [0.855, 1.005] | 128,334 → 124,958 | 0.991× [0.974, 1.810] | 46,875 |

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
| Picco RSS | MiB | 9,766 → 9,938 | 1.018× [1.016, 1.019] | 11,281 → 11,469 | 1.018× [1.014, 1.022] | 7,422 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,8080 → 3,8670 | 0.804× [0.784, 1.020] | 4,7609 → 4,0677 | 0.854× [0.726, 0.869] | 3,3521 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 18 → 35 | 1.944× [0.285, 2.444] | 12 → 20 | 2.000× [1.250, 4.242] | 636 |
| CPU di sistema | ms | 3,314 → 2,447 | 0.738× [0.656, 0.738] | 2,509 → 1,662 | 0.701× [0.627, 0.825] | 3,558 |
| CPU totale | ms | 16,046 → 9,304 | 0.572× [0.549, 0.583] | 20,659 → 14,224 | 0.701× [0.672, 0.710] | 7,762 |
| CPU utente | ms | 12,732 → 6,814 | 0.529× [0.518, 0.542] | 18,150 → 12,562 | 0.694× [0.678, 0.701] | 4,204 |
| Occupazione CPU del processo | % | 395,16 → 391,34 | 0.999× [0.977, 1.200] | 394,36 → 392,77 | 0.996× [0.863, 0.999] | 316,45 |
| RSS corrente a fine telemetria | MiB | 9,344 → 9,531 | 1.020× [1.018, 1.022] | 10,859 → 11,047 | 1.019× [1.014, 1.023] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,389 → 9,064 | 0.466× [0.460, 0.467] | 24,755 → 14,731 | 0.597× [0.584, 0.602] | 8,229 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 44 → 52 | 1.182× [1.020, 1.286] | 72 → 85 | 1.197× [1.181, 1.250] | 22 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,766 → 9,938 | 1.018× [1.016, 1.019] | 11,281 → 11,469 | 1.018× [1.014, 1.022] | 7,422 |
| Intervallo wall della telemetria | ms | 4,031 → 2,377 | 0.572× [0.457, 0.596] | 5,185 → 3,622 | 0.704× [0.673, 0.823] | 2,461 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 14,667 |
| Operazioni completate (totale) | op/s | 321.496,57 → 451.204,78 | 1.402× [1.387, 1.450] | 273.986,05 → 363.964,85 | 1.314× [1.250, 1.358] | 369.613,98 |
| Letture completate | op/s | 321.496,57 → 451.204,78 | 1.402× [1.387, 1.450] | 273.986,05 → 363.964,85 | 1.314× [1.250, 1.358] | 369.613,98 |
| Lettura completata · frequenza di servizio | op/s | 41.948,42 → 59.528,08 | 1.435× [1.394, 1.441] | 35.888,50 → 48.198,75 | 1.343× [1.276, 1.362] | 48.802,46 |
| Preparazione | ms | 27,534 → 27,719 | 0.984× [0.895, 1.027] | 45,975 → 45,082 | 0.981× [0.978, 1.013] | 19,401 |
| Durata totale del carico | ms | 6,370 → 4,539 | 0.713× [0.689, 0.721] | 7,475 → 5,627 | 0.761× [0.737, 0.800] | 5,541 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 32,604 → 18,250 | 0.560× [0.559, 0.560] | 39,208 → 24,625 | 0.628× [0.628, 0.637] | 15,125 |
| Lettura completata · P95 | µs | 53,083 → 39,542 | 0.747× [0.741, 0.760] | 61,875 → 47,417 | 0.766× [0.766, 0.850] | 56,875 |
| Lettura completata · P99 | µs | 67,666 → 59,125 | 0.844× [0.810, 0.894] | 102,458 → 86 | 0.850× [0.839, 1.060] | 84,833 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1,083 | 1.039× [0.858, 1.040] | 1,083 → 1 | 1.035× [0.923, 1.091] | 2,208 |
| Lettura completata · massimo dei campioni | µs | 198,167 → 184,542 | 0.927× [0.711, 1.029] | 245,292 → 214,917 | 0.876× [0.815, 1.070] | 137,583 |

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
| Picco RSS | MiB | 10,453 → 10,891 | 1.045× [1.040, 1.046] | 12,484 → 13,047 | 1.042× [1.041, 1.045] | 8,203 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 5,5457 → 4,3343 | 0.782× [0.780, 0.803] | 5,7012 → 4,9456 | 0.853× [0.809, 0.874] | 3,2597 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 696 → 798 | 1.192× [1.110, 1.208] | 540 → 434 | 0.849× [0.702, 0.904] | 1.796 |
| CPU di sistema | ms | 14,430 → 12,411 | 0.863× [0.860, 0.871] | 11,421 → 9,022 | 0.794× [0.759, 0.807] | 22,066 |
| CPU totale | ms | 46,843 → 32,032 | 0.677× [0.673, 0.689] | 55,666 → 41,355 | 0.738× [0.734, 0.743] | 34,347 |
| CPU utente | ms | 32,663 → 19,490 | 0.597× [0.592, 0.607] | 44,283 → 32,133 | 0.726× [0.724, 0.727] | 12,281 |
| Occupazione CPU del processo | % | 740,18 → 704,96 | 0.956× [0.943, 0.982] | 743,33 → 734,95 | 0.977× [0.917, 1.002] | 618,37 |
| RSS corrente a fine telemetria | MiB | 9,594 → 10,062 | 1.051× [1.047, 1.052] | 11,625 → 12,203 | 1.045× [1.044, 1.050] | 8,078 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 35,205 → 19,673 | 0.558× [0.554, 0.563] | 42,721 → 27,654 | 0.647× [0.644, 0.649] | 18,350 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 81 → 110 | 1.346× [1.295, 1.392] | 147 → 184 | 1.229× [1.224, 1.269] | 54 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,453 → 10,891 | 1.045× [1.040, 1.046] | 12,484 → 13,047 | 1.042× [1.041, 1.045] | 8,203 |
| Intervallo wall della telemetria | ms | 6,370 → 4,539 | 0.713× [0.689, 0.721] | 7,475 → 5,627 | 0.761× [0.737, 0.800] | 5,541 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,016 |
| Operazioni completate (totale) | op/s | 164,74 → 174,58 | 1.060× [0.950, 1.082] | 167,30 → 168,61 | 1.008× [0.992, 1.024] | 493,49 |
| Operazioni completate, checkpoint finale incluso | op/s | 164,74 → 174,58 | 1.060× [0.950, 1.082] | 167,30 → 168,61 | 1.008× [0.992, 1.024] | 464,77 |
| Scritture completate, checkpoint finale incluso | op/s | 82,37 → 87,29 | 1.060× [0.950, 1.082] | 83,65 → 84,31 | 1.008× [0.992, 1.024] | 232,38 |
| Letture completate | op/s | 82,37 → 87,29 | 1.060× [0.950, 1.082] | 83,65 → 84,31 | 1.008× [0.992, 1.024] | 246,75 |
| Lettura completata · frequenza di servizio | op/s | 32.241,62 → 53.237,15 | 1.675× [1.172, 1.875] | 30.042,35 → 42.033,97 | 1.400× [1.095, 1.445] | 159.932,03 |
| Preparazione | ms | 30,826 → 30,114 | 0.977× [0.824, 1.074] | 51,728 → 51,215 | 1.009× [0.979, 1.038] | 20,515 |
| Durata totale del carico | ms | 388,487 → 366,585 | 0.944× [0.924, 1.052] | 382,551 → 379,568 | 0.992× [0.977, 1.008] | 129,688 |
| Scritture completate | op/s | 82,37 → 87,29 | 1.060× [0.950, 1.082] | 83,65 → 84,31 | 1.008× [0.992, 1.024] | 246,75 |
| Scrittura completata · frequenza di servizio | op/s | 82,39 → 87,31 | 1.060× [0.950, 1.082] | 83,67 → 84,32 | 1.008× [0.992, 1.024] | 246,90 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 34,291 → 13,770 | 0.406× [0.344, 0.541] | 39,270 → 21,729 | 0.553× [0.540, 0.731] | 4,584 |
| Lettura completata · P95 | µs | 64,583 → 76,083 | 1.132× [0.745, 1.178] | 86,083 → 77,500 | 0.959× [0.822, 1.053] | 12,959 |
| Lettura completata · minimo dei campioni | µs | 1,334 → 1,166 | 0.879× [0.719, 1.120] | 1,125 → 0,959 | 0.852× [0.822, 1.080] | 4,166 |
| Lettura completata · massimo dei campioni | µs | 336,542 → 245,791 | 0.699× [0.655, 1.359] | 296,542 → 277,750 | 0.904× [0.835, 1.107] | 38,500 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 12,005 → 11,036 | 0.919× [0.918, 1.000] | 12,022 → 11,994 | 0.998× [0.995, 0.999] | 3,976 |
| Scrittura completata · P95 | ms | 14,943 → 14,111 | 0.944× [0.827, 1.508] | 15,914 → 13,011 | 0.938× [0.817, 0.999] | 6,041 |
| Scrittura completata · minimo dei campioni | ms | 10,010 → 9,977 | 0.997× [0.906, 0.997] | 10,100 → 10,095 | 0.992× [0.954, 1.120] | 2,946 |
| Scrittura completata · massimo dei campioni | ms | 15,954 → 15,986 | 0.905× [0.841, 1.845] | 16,019 → 13,964 | 1.001× [0.872, 1.065] | 7,688 |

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
| Picco RSS | MiB | 9,766 → 9,875 | 1.018× [1.008, 1.018] | 10,938 → 10,922 | 1.000× [0.991, 1.001] | 6,953 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,937 → 1,175 | 0.607× [0.607, 0.607] | 1,488 → 0,902 | 0.607× [0.607, 0.607] | 3,645 |
| Potenza media attribuita | W | 0,0210 → 0,0242 | 0.985× [0.844, 1.199] | 0,0171 → 0,0127 | 0.755× [0.647, 0.826] | 0,0128 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 477 → 454 | 0.952× [0.950, 1.095] | 462 → 446 | 1.015× [0.936, 1.028] | 160 |
| CPU di sistema | ms | 26,999 → 24,334 | 0.930× [0.777, 1.182] | 25,115 → 30,453 | 1.031× [0.974, 1.213] | 5,408 |
| CPU totale | ms | 39,864 → 33,628 | 0.952× [0.762, 1.056] | 37,941 → 43,380 | 1.025× [0.972, 1.143] | 6,295 |
| CPU utente | ms | 12,823 → 9,294 | 0.835× [0.725, 1.000] | 12,826 → 12,927 | 1.008× [0.967, 1.012] | 0,887 |
| Occupazione CPU del processo | % | 10,08 → 9,17 | 1.004× [0.807, 1.030] | 9,95 → 11,09 | 1.017× [0.980, 1.170] | 4,78 |
| RSS corrente a fine telemetria | MiB | 9,609 → 9,719 | 1.018× [1.008, 1.018] | 10,781 → 10,766 | 1.000× [0.991, 1.001] | 6,906 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 19,627 → 12,616 | 0.643× [0.577, 0.656] | 19,932 → 12,185 | 0.611× [0.602, 0.621] | 3,404 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,139 → 9,212 | 1.036× [0.780, 1.132] | 6,690 → 5,091 | 0.761× [0.642, 0.807] | 1,685 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 50 → 55 | 1.120× [1.019, 1.250] | 60 → 59 | 0.983× [0.917, 1.073] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,766 → 9,875 | 1.018× [1.008, 1.018] | 10,938 → 10,922 | 1.000× [0.991, 1.001] | 6,953 |
| Intervallo wall della telemetria | ms | 388,487 → 366,585 | 0.944× [0.924, 1.052] | 382,551 → 379,568 | 0.992× [0.977, 1.008] | 129,688 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,177 |
| Operazioni completate (totale) | op/s | 342,52 → 340,80 | 0.995× [0.944, 1.013] | 330,31 → 323,56 | 0.973× [0.972, 1.034] | 982,68 |
| Operazioni completate, checkpoint finale incluso | op/s | 342,52 → 340,80 | 0.995× [0.944, 1.013] | 330,31 → 323,56 | 0.973× [0.972, 1.034] | 959,97 |
| Scritture completate, checkpoint finale incluso | op/s | 85,63 → 85,20 | 0.995× [0.944, 1.013] | 82,58 → 80,89 | 0.973× [0.972, 1.034] | 239,99 |
| Letture completate | op/s | 256,89 → 255,60 | 0.995× [0.944, 1.013] | 247,73 → 242,67 | 0.973× [0.972, 1.034] | 737,01 |
| Lettura completata · frequenza di servizio | op/s | 36.846,39 → 49.789,33 | 1.350× [1.074, 1.351] | 25.239,34 → 31.735,05 | 1.253× [1.250, 1.460] | 100.283,61 |
| Preparazione | ms | 28,044 → 29,326 | 0.988× [0.903, 1.192] | 53,379 → 50,883 | 0.933× [0.918, 0.993] | 18,628 |
| Durata totale del carico | ms | 373,700 → 375,584 | 1.005× [0.987, 1.060] | 387,518 → 395,597 | 1.028× [0.967, 1.029] | 130,256 |
| Scritture completate | op/s | 85,63 → 85,20 | 0.995× [0.944, 1.013] | 82,58 → 80,89 | 0.973× [0.972, 1.034] | 245,67 |
| Scrittura completata · frequenza di servizio | op/s | 85,65 → 85,22 | 0.995× [0.944, 1.013] | 82,60 → 80,91 | 0.973× [0.972, 1.034] | 245,79 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 26,792 → 13,583 | 0.507× [0.489, 0.741] | 40,416 → 25,126 | 0.623× [0.542, 0.641] | 7,312 |
| Lettura completata · P95 | µs | 104,417 → 118,125 | 0.912× [0.804, 2.328] | 176,750 → 101,125 | 0.572× [0.401, 1.489] | 25,958 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 1 | 1.091× [1.045, 1.455] | 1,125 → 1,042 | 0.893× [0.778, 1.000] | 2,708 |
| Lettura completata · massimo dei campioni | µs | 389,042 → 362,292 | 0.904× [0.879, 1.024] | 481 → 459,375 | 0.955× [0.862, 1.011] | 46,833 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,902 → 11,969 | 1.014× [0.929, 1.078] | 12,009 → 12,036 | 1.002× [0.957, 1.003] | 3,995 |
| Scrittura completata · P95 | ms | 14,907 → 12,955 | 0.940× [0.767, 1.005] | 13,943 → 14,031 | 1.026× [1.004, 1.079] | 4,843 |
| Scrittura completata · minimo dei campioni | ms | 10,043 → 10,027 | 1.007× [0.998, 1.013] | 9,938 → 9,969 | 1.044× [0.974, 1.111] | 3,057 |
| Scrittura completata · massimo dei campioni | ms | 17,995 → 15,027 | 0.751× [0.722, 1.386] | 15,030 → 19,271 | 1.172× [0.998, 1.467] | 7,461 |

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
| Picco RSS | MiB | 9,953 → 9,984 | 1.000× [0.998, 1.013] | 11,344 → 11,344 | 1.000× [0.886, 1.001] | 7,219 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,937 → 1,175 | 0.607× [0.607, 0.607] | 1,488 → 0,902 | 0.607× [0.607, 0.607] | 3,645 |
| Potenza media attribuita | W | 0,0257 → 0,0181 | 0.526× [0.459, 0.829] | 0,0214 → 0,0169 | 0.800× [0.682, 0.951] | 0,0222 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 454 → 459 | 0.993× [0.950, 1.106] | 470 → 475 | 1.027× [1.011, 1.052] | 195 |
| CPU di sistema | ms | 20,842 → 22,853 | 1.096× [1.085, 1.135] | 26,876 → 25,458 | 1.027× [0.876, 1.063] | 5,660 |
| CPU totale | ms | 33,368 → 36,454 | 1.092× [1.043, 1.099] | 41,321 → 37,639 | 0.965× [0.854, 1.012] | 6,922 |
| CPU utente | ms | 12,526 → 12,554 | 1.040× [0.965, 1.086] | 15,001 → 12,720 | 0.819× [0.812, 0.984] | 1,262 |
| Occupazione CPU del processo | % | 8,93 → 9,71 | 1.056× [1.037, 1.087] | 10,50 → 10,05 | 0.938× [0.883, 0.984] | 5,70 |
| RSS corrente a fine telemetria | MiB | 9,766 → 9,797 | 1.000× [0.998, 1.013] | 11,156 → 11,156 | 1.000× [0.892, 1.003] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 20,404 → 12,314 | 0.604× [0.572, 0.614] | 19,676 → 11,691 | 0.590× [0.590, 0.627] | 3,389 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,595 → 6,994 | 0.557× [0.461, 0.819] | 8,408 → 6,698 | 0.773× [0.701, 0.978] | 2,921 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 74 → 78 | 1.040× [0.946, 1.081] | 86 → 91 | 1.070× [1.000, 1.087] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,953 → 9,984 | 1.000× [0.998, 1.013] | 11,344 → 11,344 | 1.000× [0.886, 1.001] | 7,219 |
| Intervallo wall della telemetria | ms | 373,700 → 375,584 | 1.005× [0.987, 1.060] | 387,518 → 395,597 | 1.028× [0.967, 1.029] | 130,256 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,209 |
| Operazioni completate (totale) | op/s | 730,11 → 672,18 | 0.961× [0.877, 1.022] | 674,44 → 662,10 | 0.956× [0.917, 1.008] | 2.098,94 |
| Operazioni completate, checkpoint finale incluso | op/s | 730,11 → 672,18 | 0.961× [0.877, 1.022] | 674,44 → 662,10 | 0.956× [0.917, 1.008] | 1.983,06 |
| Scritture completate, checkpoint finale incluso | op/s | 91,26 → 84,02 | 0.961× [0.877, 1.022] | 84,31 → 82,76 | 0.956× [0.917, 1.008] | 247,88 |
| Letture completate | op/s | 638,85 → 588,16 | 0.961× [0.877, 1.022] | 590,14 → 579,34 | 0.956× [0.917, 1.008] | 1.836,58 |
| Lettura completata · frequenza di servizio | op/s | 19.961,24 → 26.397,56 | 1.233× [1.079, 1.502] | 17.753,57 → 20.886,16 | 1.184× [1.139, 1.429] | 51.857,78 |
| Preparazione | ms | 30,436 → 29,605 | 1.002× [0.844, 1.060] | 52,886 → 52,428 | 0.908× [0.893, 1.022] | 21,315 |
| Durata totale del carico | ms | 350,630 → 380,852 | 1.041× [0.978, 1.140] | 379,573 → 386,647 | 1.046× [0.992, 1.091] | 121,966 |
| Scritture completate | op/s | 91,26 → 84,02 | 0.961× [0.877, 1.022] | 84,31 → 82,76 | 0.956× [0.917, 1.008] | 262,37 |
| Scrittura completata · frequenza di servizio | op/s | 91,30 → 84,06 | 0.961× [0.877, 1.022] | 84,35 → 82,78 | 0.956× [0.917, 1.008] | 262,82 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 38,750 → 22,126 | 0.562× [0.419, 0.631] | 44,458 → 25,916 | 0.583× [0.557, 0.691] | 11 |
| Lettura completata · P95 | µs | 99,917 → 165,125 | 1.123× [0.862, 1.945] | 183 → 218,750 | 1.010× [0.933, 1.433] | 71,583 |
| Lettura completata · P99 | µs | 591,833 → 471,292 | 0.821× [0.674, 1.255] | 643,500 → 444,500 | 0.702× [0.609, 0.844] | 141,958 |
| Lettura completata · minimo dei campioni | µs | 1,458 → 1,333 | 0.923× [0.743, 1.142] | 1,333 → 1,041 | 0.889× [0.676, 0.969] | 2,584 |
| Lettura completata · massimo dei campioni | µs | 624,167 → 608,667 | 0.975× [0.904, 1.052] | 680,958 → 648,250 | 0.952× [0.924, 0.967] | 180,125 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 10,978 → 11,938 | 1.008× [0.997, 1.091] | 11,971 → 12,023 | 1.037× [0.955, 1.092] | 3,972 |
| Scrittura completata · P95 | ms | 12,936 → 14,243 | 1.084× [0.946, 1.395] | 13,085 → 14,841 | 1.153× [1.134, 1.169] | 4,444 |
| Scrittura completata · minimo dei campioni | ms | 9,947 → 9,209 | 0.927× [0.905, 0.997] | 10,016 → 9,946 | 0.995× [0.982, 1.002] | 2,935 |
| Scrittura completata · massimo dei campioni | ms | 13,000 → 15,269 | 1.168× [0.852, 1.472] | 14,878 → 16,114 | 1.087× [1.073, 1.171] | 7,782 |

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
| Picco RSS | MiB | 10,562 → 10,609 | 1.004× [1.000, 1.006] | 13,078 → 12,500 | 0.965× [0.956, 0.998] | 7,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,937 → 1,175 | 0.607× [0.607, 0.607] | 1,488 → 0,902 | 0.607× [0.607, 0.607] | 3,645 |
| Potenza media attribuita | W | 0,0328 → 0,0239 | 0.760× [0.585, 0.827] | 0,0359 → 0,0330 | 0.864× [0.753, 1.643] | 0,0411 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 572 → 581 | 1.032× [0.899, 1.047] | 588 → 603 | 1.009× [1.000, 1.079] | 331 |
| CPU di sistema | ms | 26,186 → 28,311 | 1.211× [1.019, 1.259] | 30,652 → 30,069 | 0.876× [0.570, 0.981] | 9,967 |
| CPU totale | ms | 39,518 → 43,273 | 1.132× [0.971, 1.143] | 47,380 → 45,500 | 0.875× [0.553, 0.960] | 13,319 |
| CPU utente | ms | 15,063 → 14,962 | 0.951× [0.875, 1.006] | 17,629 → 15,428 | 0.875× [0.530, 0.922] | 3,291 |
| Occupazione CPU del processo | % | 11,47 → 10,83 | 0.993× [0.933, 1.168] | 12,66 → 11,34 | 0.837× [0.507, 0.968] | 10,50 |
| RSS corrente a fine telemetria | MiB | 9,906 → 10 | 1.009× [1.008, 1.013] | 12,266 → 11,891 | 0.975× [0.969, 0.987] | 7,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 7,625 → 4,625 | 0.607× [0.607, 0.607] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 21,747 → 12,144 | 0.583× [0.532, 0.620] | 20,088 → 11,962 | 0.580× [0.556, 0.611] | 3,619 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 12,243 → 9,098 | 0.743× [0.666, 0.860] | 13,960 → 12,422 | 0.857× [0.787, 1.791] | 5,137 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 104 → 109 | 1.019× [1.009, 1.048] | 154 → 163 | 1.066× [0.994, 1.169] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,562 → 10,609 | 1.004× [1.000, 1.006] | 13,078 → 12,500 | 0.965× [0.956, 0.998] | 7,781 |
| Intervallo wall della telemetria | ms | 350,630 → 380,852 | 1.041× [0.978, 1.140] | 379,573 → 386,647 | 1.046× [0.992, 1.091] | 121,966 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,125 |
| Operazioni completate (totale) | op/s | 173,03 → 176,22 | 1.001× [0.981, 1.032] | 172,90 → 173,41 | 1.001× [0.999, 1.003] | 510,22 |
| Operazioni completate, checkpoint finale incluso | op/s | 173,03 → 176,22 | 1.001× [0.981, 1.032] | 172,90 → 173,41 | 1.001× [0.999, 1.003] | 505,22 |
| Scritture completate, checkpoint finale incluso | op/s | 86,51 → 88,11 | 1.001× [0.981, 1.032] | 86,45 → 86,70 | 1.001× [0.999, 1.003] | 252,61 |
| Letture completate | op/s | 86,51 → 88,11 | 1.001× [0.981, 1.032] | 86,45 → 86,70 | 1.001× [0.999, 1.003] | 255,11 |
| Lettura completata · frequenza di servizio | op/s | 53.802,11 → 83.031,59 | 1.514× [1.424, 1.643] | 39.980,78 → 51.081,04 | 1.278× [1.155, 1.424] | 208.552,61 |
| Preparazione | ms | 23,918 → 23,551 | 0.997× [0.916, 1.143] | 36,777 → 37,556 | 1.000× [0.944, 1.112] | 15,017 |
| Durata totale del carico | s | 1,480 → 1,453 | 0.999× [0.969, 1.019] | 1,481 → 1,476 | 0.999× [0.997, 1.001] | 0,502 |
| Scritture completate | op/s | 86,51 → 88,11 | 1.001× [0.981, 1.032] | 86,45 → 86,70 | 1.001× [0.999, 1.003] | 255,11 |
| Scrittura completata · frequenza di servizio | op/s | 86,52 → 88,11 | 1.001× [0.981, 1.032] | 86,45 → 86,71 | 1.001× [0.999, 1.003] | 255,16 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 20,625 → 15,750 | 0.764× [0.703, 0.782] | 33,062 → 25,708 | 0.883× [0.599, 0.932] | 4,250 |
| Lettura completata · P95 | µs | 36,750 → 19,708 | 0.536× [0.460, 0.617] | 50,041 → 40 | 0.799× [0.722, 0.799] | 6,750 |
| Lettura completata · P99 | µs | 51 → 87,041 | 1.037× [0.796, 2.330] | 101,208 → 100,333 | 1.060× [0.751, 1.185] | 11,667 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,209 | 0.967× [0.879, 0.967] | 1,083 → 1,250 | 1.200× [1.154, 1.310] | 4,041 |
| Lettura completata · massimo dei campioni | µs | 306,459 → 254,709 | 0.906× [0.828, 0.945] | 319,708 → 365,333 | 1.143× [0.844, 1.192] | 35,833 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,616 → 11,081 | 0.954× [0.940, 1.002] | 11,416 → 11,043 | 0.999× [0.967, 1.002] | 3,990 |
| Scrittura completata · P95 | ms | 13,054 → 12,139 | 0.930× [0.925, 1.143] | 13,041 → 13,032 | 0.999× [0.922, 1.008] | 4,029 |
| Scrittura completata · P99 | ms | 16,012 → 13,292 | 0.830× [0.778, 1.282] | 15,007 → 18,762 | 0.996× [0.924, 1.275] | 6,003 |
| Scrittura completata · minimo dei campioni | ms | 9,864 → 9,640 | 1.010× [0.900, 1.360] | 9,000 → 9,027 | 1.008× [1.002, 1.069] | 2,932 |
| Scrittura completata · massimo dei campioni | ms | 18,898 → 17,637 | 0.932× [0.793, 1.330] | 17,836 → 19,979 | 1.058× [1.049, 1.120] | 7,688 |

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
| Spazio allocato dal filesystem | MiB | 12,953 → 12,516 | 1.000× [0.952, 1.008] | 13,031 → 13,312 | 0.993× [0.993, 1.022] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,531 → 12,531 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,344 → 8,625 | 1.034× [1.022, 1.036] | 9,078 → 9,062 | 0.998× [0.976, 1.007] | 6,844 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,487 → 1,508 | 0.607× [0.607, 0.607] | 2,434 → 1,476 | 0.607× [0.607, 0.607] | 89,800 |
| Potenza media attribuita | W | 0,0102 → 0,0135 | 1.317× [0.396, 1.499] | 0,0173 → 0,0092 | 0.654× [0.532, 0.714] | 0,0080 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.751 → 1.778 | 0.998× [0.993, 1.041] | 1.802 → 1.809 | 1.003× [0.999, 1.004] | 540 |
| CPU di sistema | ms | 99,052 → 91,540 | 0.957× [0.821, 0.990] | 91,584 → 105,658 | 1.046× [0.977, 1.182] | 31,468 |
| CPU totale | ms | 159,134 → 143,714 | 0.912× [0.792, 1.094] | 138,272 → 158,645 | 1.031× [0.973, 1.151] | 35,558 |
| CPU utente | ms | 57,398 → 47,759 | 0.832× [0.745, 1.343] | 51,064 → 51,424 | 1.007× [0.964, 1.089] | 3,671 |
| Occupazione CPU del processo | % | 10,67 → 9,63 | 0.895× [0.818, 1.095] | 9,50 → 10,43 | 1.029× [0.973, 1.154] | 6,91 |
| RSS corrente a fine telemetria | MiB | 8,188 → 8,469 | 1.034× [1.023, 1.036] | 8,922 → 8,906 | 0.998× [0.977, 1.007] | 6,797 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,500 → 18,500 | 0.607× [0.607, 0.607] | 30,500 → 18,500 | 0.607× [0.607, 0.607] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 20,615 → 12,734 | 0.607× [0.595, 0.626] | 20,599 → 12,531 | 0.607× [0.606, 0.608] | 3,496 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,111 → 20,188 | 1.342× [0.396, 1.452] | 24,343 → 13,612 | 0.654× [0.532, 0.712] | 4,027 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 43 → 60 | 1.395× [1.086, 1.500] | 60 → 62 | 1.000× [0.984, 1.067] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,344 → 8,625 | 1.034× [1.022, 1.036] | 9,078 → 9,062 | 0.998× [0.976, 1.007] | 6,844 |
| Intervallo wall della telemetria | s | 1,480 → 1,453 | 0.999× [0.969, 1.019] | 1,481 → 1,476 | 0.999× [0.997, 1.001] | 0,502 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 13,313 → 11,377 | 0.857× [0.855, 0.952] | 12,333 → 12,279 | 0.933× [0.921, 1.005] | 8,434 |
| Commit | ms | 13,313 → 11,377 | 0.857× [0.855, 0.952] | 12,333 → 12,279 | 0.933× [0.921, 1.005] | 4,356 |
| Caricamento con tutte le fasi previste | ms | 14,117 → 12,183 | 0.863× [0.863, 0.942] | 26,113 → 26,170 | 1.003× [0.964, 1.004] | 8,947 |
| Righe, tutte le fasi previste | righe/s | 70.837,4 → 82.082,7 | 1.158× [1.062, 1.159] | 38.294,9 → 38.212,4 | 0.997× [0.996, 1.037] | 111.772,4 |
| Consolidamento | ms | — | — | 12,994 → 12,977 | 1.003× [0.999, 1.076] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 340.947,83 → 287.108,81 | 0.842× [0.739, 0.882] | 294.846,09 → 275.209,16 | 0.889× [0.809, 1.064] | 264.326,50 |
| Caricamento durevole | ms | 14,117 → 12,183 | 0.863× [0.863, 0.942] | 13,119 → 13,105 | 0.935× [0.928, 1.009] | 8,947 |
| Righe durevoli | righe/s | 70.837,4 → 82.082,7 | 1.158× [1.062, 1.159] | 76.226,0 → 76.309,4 | 1.070× [0.991, 1.077] | 111.772,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.770,09 → 45.146,32 | 0.984× [0.917, 1.029] | 46.100,79 → 44.843,05 | 1.061× [0.925, 1.084] | 54.225,23 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 376.222,72 → 382.204,56 | 1.032× [1.003, 1.162] | 363.636,36 → 315.756,24 | 0.891× [0.868, 1.080] | 28.999,80 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 187.504,69 → 192.004,92 | 1.024× [0.700, 1.318] | 171.667,93 → 222.212,35 | 1.300× [1.054, 1.324] | 7.603,13 |
| Caricamento SQL | µs | 814,541 → 805,458 | 0.971× [0.807, 1.002] | 785,417 → 825,750 | 1.059× [0.956, 1.061] | 512,750 |
| Righe caricate | righe/s | 1.227.685,3 → 1.241.529,7 | 1.030× [0.998, 1.239] | 1.273.209,0 → 1.211.020,3 | 0.945× [0.943, 1.046] | 1.950.268,2 |
| Apertura e DDL | ms | 19,416 → 19,792 | 1.030× [0.925, 1.053] | 19,535 → 20,872 | 1.071× [0.896, 1.106] | 8,752 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 324.338,35 → 543.065,06 | 1.745× [0.980, 1.751] | 495.884,16 → 491.883,92 | 0.992× [0.745, 1.048] | 228.571,43 |
| Riapertura | µs | 225,875 → 219,334 | 0.971× [0.901, 0.975] | 224,250 → 230,917 | 1.009× [0.979, 1.030] | 660,375 |
| Transazione con rollback | µs | 38,417 → 36,292 | 0.945× [0.904, 0.971] | 41,459 → 37,917 | 1.002× [0.915, 1.266] | 13,958 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 85.713,31 → 91.674,15 | 1.070× [1.059, 1.120] | 86.578,59 → 82.476,95 | 0.946× [0.904, 0.953] | 32.894,52 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 69,750 → 67,500 | 1.006× [0.968, 1.099] | 63,875 → 72,250 | 1.004× [1.003, 1.259] | 13,500 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,334 → 2,792 | 2.093× [2.032, 2.576] | 1,417 → 3,334 | 2.223× [2.117, 2.515] | 3,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,041 → 1,209 | 1.103× [1.000, 1.161] | 1,084 → 1,042 | 0.962× [0.961, 0.966] | 3,208 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,125 → 9,375 | 1.154× [0.965, 1.261] | 8,958 → 9,417 | 1.159× [0.953, 1.189] | 4,958 |
| Equi-JOIN · prima chiamata | µs | 68,166 → 72,916 | 1.034× [0.993, 1.132] | 86,625 → 73,792 | 0.949× [0.836, 1.152] | 37,417 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,958 → 19,292 | 0.922× [0.835, 1.062] | 19,875 → 20,209 | 0.957× [0.897, 1.105] | 16,541 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,250 → 13,833 | 0.982× [0.927, 1.019] | 13,791 → 13,416 | 0.973× [0.969, 1.019] | 14,917 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 33,209 → 38,500 | 1.192× [0.863, 1.206] | 38,334 → 37,792 | 0.907× [0.907, 0.986] | 24,417 |
| SUM filtrata · prima chiamata | µs | 109,708 → 109,042 | 0.994× [0.994, 1.027] | 127,500 → 133,209 | 1.040× [1.017, 1.108] | 44,750 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,708 → 1,667 | 0.979× [0.951, 1.001] | 1,792 → 1,667 | 0.951× [0.930, 1.065] | 33,875 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 → 1,500 | 1.000× [0.920, 1.000] | 1,625 → 1,583 | 0.952× [0.949, 0.974] | 33,583 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,583 → 6,583 | 0.943× [0.775, 1.053] | 6,542 → 7,583 | 1.011× [0.916, 1.382] | 35,917 |
| GROUP BY COUNT · prima chiamata | µs | 201,125 → 205,875 | 1.012× [0.988, 1.024] | 222,208 → 225,417 | 0.998× [0.994, 1.014] | 153,792 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,958 → 3,583 | 0.905× [0.620, 1.420] | 3,709 → 3,292 | 0.933× [0.775, 0.938] | 130,417 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,125 → 2,833 | 0.936× [0.853, 1.015] | 3,042 → 3 | 0.943× [0.937, 0.986] | 127,916 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 9,375 → 11,667 | 1.244× [0.825, 1.623] | 10,625 → 9,500 | 0.894× [0.793, 0.912] | 137,750 |
| Ricerca puntuale · prima chiamata | µs | 51,958 → 41,292 | 0.831× [0.771, 0.846] | 78,375 → 72,959 | 0.931× [0.892, 0.982] | 9,583 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,417 → 1,250 | 0.883× [0.763, 0.970] | 1,333 → 1,250 | 1.000× [0.875, 1.148] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,125 | 0.931× [0.818, 1.000] | 1,166 → 1,166 | 1.077× [0.929, 1.100] | 3,917 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,875 → 4,292 | 0.589× [0.570, 1.034] | 5,083 → 4,875 | 0.966× [0.959, 0.969] | 5,250 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 72,709 → 69,500 | 0.937× [0.908, 0.956] | 108,542 → 102,500 | 0.945× [0.944, 0.991] | 35,791 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,417 → 9,208 | 0.840× [0.807, 1.104] | 9,833 → 13 | 1.432× [1.210, 1.472] | 30,708 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,125 → 8,583 | 0.947× [0.941, 1.000] | 9,625 → 8,625 | 1.010× [0.892, 1.091] | 26,667 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 18 → 16,458 | 0.914× [0.781, 0.997] | 20,334 → 14,459 | 0.852× [0.697, 0.956] | 34,167 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,578 → 7,578 | 0.996× [0.994, 1.006] | 7,531 → 7,562 | 1.004× [0.994, 1.015] | 6,641 |
| Picco RSS, consolidamento | MiB | — | — | 7,984 → 7,953 | 0.996× [0.988, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 7,062 → 7,062 | 1.000× [0.996, 1.004] | 7,047 → 7,062 | 1.002× [0.996, 1.004] | 6,641 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 606,21 → 606,21 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,453 → 6,500 | 1.007× [1.005, 1.007] | 6,469 → 6,484 | 1.002× [1.000, 1.002] | 6,516 |
| Picco RSS | MiB | 8,547 → 8,469 | 0.991× [0.985, 1.002] | 8,891 → 8,844 | 0.998× [0.993, 1.011] | 6,875 |
| Picco RSS, riapertura | MiB | 8,547 → 8,453 | 0.991× [0.987, 1.000] | 8,875 → 8,844 | 1.000× [0.993, 1.012] | 6,875 |
| Picco RSS, transazione con rollback | MiB | 8,516 → 8,438 | 0.993× [0.989, 1.000] | 8,859 → 8,812 | 0.998× [0.991, 1.011] | 6,875 |
| RSS corrente | MiB | 8,547 → 8,469 | 0.991× [0.985, 1.002] | 8,891 → 8,844 | 0.998× [0.993, 1.011] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,138 → 1,475 | 0.690× [0.690, 0.690] | 2,223 → 1,500 | 0.675× [0.675, 0.675] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 29,184 → 20,139 | 0.690× [0.690, 0.690] | 56,149 → 37,888 | 0.675× [0.675, 0.675] | 6,144 |
| Potenza media attribuita | W | 0,2522 → 0,2647 | 1.049× [1.039, 1.127] | 0,2308 → 0,2311 | 0.989× [0.960, 1.089] | 0,5177 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 33 → 34 | 1.000× [1.000, 1.091] | 50 → 50 | 1.020× [0.980, 1.042] | 21 |
| CPU totale per riga logica del carico | ns/riga | 4.850 → 4.695 | 0.968× [0.898, 0.982] | 7.059 → 6.871 | 0.980× [0.959, 0.983] | 4.676 |
| CPU di sistema | ms | 3,239 → 3,110 | 0.960× [0.878, 0.976] | 4,744 → 4,561 | 0.961× [0.957, 0.993] | 2,360 |
| CPU totale | ms | 4,850 → 4,695 | 0.968× [0.898, 0.982] | 7,059 → 6,871 | 0.980× [0.959, 0.983] | 4,676 |
| CPU utente | ms | 1,611 → 1,587 | 0.985× [0.940, 0.992] | 2,350 → 2,310 | 0.963× [0.963, 1.020] | 2,344 |
| Occupazione CPU del processo | % | 13,95 → 14,12 | 0.995× [0.963, 1.023] | 15,34 → 14,18 | 0.971× [0.917, 1.026] | 23,71 |
| RSS corrente a fine telemetria | MiB | 8,547 → 8,469 | 0.991× [0.985, 1.002] | 8,891 → 8,844 | 0.998× [0.993, 1.011] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 0,668 → 0,461 | 0.690× [0.690, 0.690] | 1,285 → 0,867 | 0.675× [0.675, 0.675] | 0,141 |
| Velocità di scrittura attribuita | MiB/s | 19,218 → 13,625 | 0.719× [0.709, 0.740] | 26,952 → 18,021 | 0.668× [0.645, 0.704] | 6,988 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,765 → 8,948 | 1.021× [0.997, 1.051] | 11,073 → 11,121 | 1.004× [0.999, 1.044] | 10,137 |
| Energia attribuita per riga logica del carico | nJ/riga | 8.765,49 → 8.947,89 | 1.021× [0.997, 1.051] | 11.072,84 → 11.121,31 | 1.004× [0.999, 1.044] | 10.136,71 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 203 → 198 | 0.975× [0.961, 1.005] | 225 → 222 | 0.996× [0.982, 1.027] | 100 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,547 → 8,469 | 0.991× [0.985, 1.002] | 8,891 → 8,844 | 0.998× [0.993, 1.011] | 6,875 |
| Intervallo wall della telemetria | ms | 34,758 → 33,831 | 0.960× [0.932, 0.973] | 47,683 → 48,122 | 1.010× [0.958, 1.045] | 20,125 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 16,278 → 16,536 | 1.017× [0.958, 1.137] | 15,317 → 15,434 | 1.005× [0.951, 1.008] | 8,462 |
| Commit | ms | 16,278 → 16,536 | 1.017× [0.958, 1.137] | 15,317 → 15,434 | 1.005× [0.951, 1.008] | 4,152 |
| Caricamento con tutte le fasi previste | ms | 19,132 → 19,388 | 1.013× [0.963, 1.121] | 37,360 → 38,408 | 1.028× [1.026, 1.031] | 13,146 |
| Righe, tutte le fasi previste | righe/s | 522.682,2 → 515.778,5 | 0.987× [0.892, 1.039] | 267.666,0 → 260.363,0 | 0.973× [0.970, 0.975] | 760.678,1 |
| Consolidamento | ms | — | — | 19,090 → 20,171 | 1.055× [1.054, 1.099] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 327.868,85 → 310.887,27 | 0.905× [0.880, 1.075] | 284.349,41 → 277.793,21 | 0.979× [0.820, 1.545] | 214.675,20 |
| Caricamento durevole | ms | 19,132 → 19,388 | 1.013× [0.963, 1.121] | 18,216 → 18,275 | 1.001× [0.956, 1.007] | 13,146 |
| Righe durevoli | righe/s | 522.682,2 → 515.778,5 | 0.987× [0.892, 1.039] | 548.961,6 → 547.186,9 | 0.999× [0.993, 1.046] | 760.678,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 45.575,94 → 47.337,73 | 1.024× [0.993, 1.046] | 48.076,92 → 47.392,92 | 0.986× [0.927, 1.014] | 54.995,82 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 348.845,32 → 390.869,29 | 1.072× [1.026, 1.124] | 370.342,94 → 328.752,71 | 1.027× [0.888, 1.035] | 3.333,15 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 195.442,29 → 220.594,72 | 1.084× [0.811, 1.160] | 196.401,92 → 246.402,52 | 1.113× [0.995, 1.402] | 774,61 |
| Caricamento SQL | ms | 2,855 → 2,880 | 0.992× [0.988, 1.037] | 2,826 → 2,841 | 0.990× [0.980, 1.006] | 4,756 |
| Righe caricate | righe/s | 3.502.933,7 → 3.472.725,0 | 1.008× [0.964, 1.012] | 3.538.936,1 → 3.519.938,2 | 1.010× [0.995, 1.020] | 2.102.459,6 |
| Apertura e DDL | ms | 19,676 → 21,042 | 1.075× [0.988, 1.150] | 19,825 → 21,912 | 1.232× [0.885, 1.240] | 8,863 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 478.102,89 → 535.618,64 | 1.023× [0.977, 1.120] | 510.620,92 → 514.986,10 | 1.013× [0.775, 1.017] | 219.384,84 |
| Riapertura | µs | 218,209 → 227,625 | 1.031× [1.030, 1.095] | 218,250 → 228,291 | 1.043× [1.007, 1.079] | 682,250 |
| Transazione con rollback | µs | 38,375 → 38,917 | 1.014× [1.010, 1.078] | 36,500 → 37,958 | 1.010× [0.982, 1.073] | 32,792 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 88.625,77 → 94.864,06 | 1.070× [0.966, 1.225] | 88.495,58 → 84.506,57 | 0.942× [0.764, 1.163] | 32.644,32 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 67,792 → 78,125 | 1.136× [1.094, 1.184] | 64,500 → 74,584 | 1.182× [1.056, 1.285] | 15,500 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,375 → 1,458 | 1.060× [1.028, 1.138] | 3 → 1,458 | 0.486× [0.462, 1.097] | 4,417 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1 → 0,958 | 0.999× [0.885, 1.042] | 1,125 → 1 | 0.963× [0.889, 1.000] | 4,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,166 → 8,333 | 1.130× [0.915, 1.332] | 8,667 → 11,209 | 1.293× [0.751, 1.436] | 5,750 |
| Equi-JOIN · prima chiamata | µs | 68,917 → 75,709 | 1.050× [1.002, 1.147] | 70,833 → 71,166 | 1.005× [0.891, 1.137] | 38,584 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,958 → 16,834 | 0.933× [0.859, 1.009] | 16,708 → 17,584 | 1.052× [0.984, 1.062] | 16,417 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,375 → 13,250 | 0.988× [0.909, 1.025] | 13,167 → 13,750 | 1.006× [0.971, 1.225] | 14,834 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 36,458 → 38,875 | 1.064× [1.035, 1.095] | 35,166 → 35,541 | 1.011× [0.918, 1.224] | 23,292 |
| SUM filtrata · prima chiamata | µs | 686,916 → 692,875 | 1.009× [0.988, 1.028] | 788,292 → 792,042 | 0.996× [0.989, 1.031] | 312,167 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,667 | 0.953× [0.891, 0.976] | 1,708 → 1,625 | 0.951× [0.818, 1.025] | 299,792 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,583 → 1,459 | 0.922× [0.834, 0.999] | 1,500 → 1,375 | 0.917× [0.869, 0.945] | 299,042 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,625 → 6,250 | 0.943× [0.910, 0.954] | 6,959 → 8,541 | 1.080× [0.988, 1.227] | 301,958 |
| GROUP BY COUNT · prima chiamata | ms | 1,590 → 1,602 | 1.019× [0.964, 1.030] | 1,663 → 1,641 | 0.987× [0.984, 1.003] | 1,363 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,003 | 0.850× [0.680, 0.976] | 0,004 → 0,003 | 0.854× [0.726, 0.918] | 1,287 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.957× [0.880, 0.986] | 0,003 → 0,003 | 0.970× [0.928, 1.031] | 1,282 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,010 | 1.225× [0.992, 1.801] | 0,010 → 0,008 | 0.848× [0.580, 1.253] | 1,303 |
| Ricerca puntuale · prima chiamata | µs | 50,958 → 41,167 | 0.819× [0.808, 0.828] | 76,583 → 71,875 | 0.961× [0.875, 0.972] | 9,667 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,250 → 1,292 | 1.069× [0.936, 1.167] | 1,292 → 1,292 | 0.967× [0.912, 1.206] | 4,291 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,125 → 1,084 | 0.963× [0.930, 1.000] | 1,125 → 1,083 | 1.000× [0.963, 1.000] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,333 → 4,500 | 0.859× [0.581, 1.116] | 4,708 → 4,792 | 1.018× [0.973, 1.125] | 5,500 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 78,375 → 69,917 | 0.908× [0.860, 0.925] | 101,792 → 98,334 | 0.990× [0.822, 1.002] | 34,792 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,500 → 8,916 | 0.939× [0.728, 0.972] | 9,375 → 11 | 1.173× [0.942, 1.402] | 31,708 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,416 → 8,291 | 1.021× [0.985, 1.034] | 8,500 → 8,208 | 0.966× [0.929, 1.094] | 26,083 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 18,417 → 16,875 | 0.937× [0.774, 1.188] | 18 → 18,292 | 1.089× [0.769, 1.292] | 34,584 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 2,172 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 8,906 → 8,891 | 1.000× [0.998, 1.000] | 8,891 → 8,891 | 0.998× [0.998, 1.004] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 9,922 → 9,922 | 1.000× [0.989, 1.003] | — |
| Picco RSS, caricamento sql | MiB | 7,125 → 7,141 | 1.002× [1.000, 1.002] | 7,141 → 7,141 | 0.998× [0.998, 1.002] | 6,766 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 2,172 → 2,172 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 227,74 → 227,74 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,484 | 1.002× [1.002, 1.005] | 6,469 → 6,484 | 1.002× [1.002, 1.005] | 6,516 |
| Picco RSS | MiB | 9,875 → 9,781 | 0.991× [0.991, 0.995] | 10,859 → 10,797 | 0.994× [0.991, 0.996] | 7,312 |
| Picco RSS, riapertura | MiB | 9,875 → 9,781 | 0.992× [0.991, 0.995] | 10,859 → 10,797 | 0.994× [0.990, 0.996] | 7,250 |
| Picco RSS, transazione con rollback | MiB | 9,859 → 9,750 | 0.992× [0.989, 0.994] | 10,844 → 10,766 | 0.993× [0.986, 0.996] | 7,234 |
| RSS corrente | MiB | 9,875 → 9,781 | 0.991× [0.991, 0.995] | 10,859 → 10,797 | 0.994× [0.991, 0.996] | 7,312 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,500 → 2,421 | 0.968× [0.968, 0.968] | 2,473 → 2,437 | 0.985× [0.985, 0.985] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,752 → 10,411 | 0.968× [0.968, 0.968] | 23,467 → 23,125 | 0.985× [0.985, 0.985] | 1,502 |
| Potenza media attribuita | W | 0,3693 → 0,3412 | 0.924× [0.922, 1.033] | 0,4044 → 0,3894 | 0.916× [0.909, 1.031] | 0,8682 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 37 | 1.088× [1.000, 1.114] | 55 → 58 | 1.074× [1.000, 1.091] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.158 → 1.160,90 | 1.006× [0.991, 1.017] | 1.917 → 1.931,60 | 0.989× [0.988, 1.011] | 1.804,50 |
| CPU di sistema | ms | 4,687 → 4,776 | 1.006× [0.990, 1.021] | 7,669 → 7,527 | 0.969× [0.937, 1.015] | 2,920 |
| CPU totale | ms | 11,580 → 11,609 | 1.006× [0.991, 1.017] | 19,170 → 19,316 | 0.989× [0.988, 1.011] | 18,045 |
| CPU utente | ms | 6,892 → 6,882 | 1.005× [0.991, 1.014] | 11,554 → 11,689 | 1.009× [1.001, 1.026] | 15,196 |
| Occupazione CPU del processo | % | 28,04 → 26,79 | 0.935× [0.933, 1.016] | 31,42 → 30,27 | 0.907× [0.907, 1.033] | 54,67 |
| RSS corrente a fine telemetria | MiB | 9,875 → 9,781 | 0.991× [0.991, 0.995] | 10,859 → 10,797 | 0.994× [0.991, 0.996] | 7,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,461 → 2,383 | 0.968× [0.968, 0.968] | 5,371 → 5,293 | 0.985× [0.985, 0.985] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 60,318 → 54,300 | 0.900× [0.889, 0.993] | 88,346 → 82,672 | 0.905× [0.904, 1.006] | 10,380 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,080 → 14,998 | 1.007× [0.992, 1.007] | 24,756 → 24,821 | 0.997× [0.991, 1.009] | 28,657 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.508,02 → 1.499,80 | 1.007× [0.992, 1.007] | 2.475,58 → 2.482,07 | 0.997× [0.991, 1.009] | 2.865,70 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 288 → 282 | 0.979× [0.979, 0.989] | 351 → 347 | 0.989× [0.983, 0.991] | 129 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 9,875 → 9,781 | 0.991× [0.991, 0.995] | 10,859 → 10,797 | 0.994× [0.991, 0.996] | 7,312 |
| Intervallo wall della telemetria | ms | 40,799 → 43,882 | 1.076× [0.975, 1.089] | 60,796 → 64,024 | 1.089× [0.979, 1.090] | 33,116 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 19,193 → 17,975 | 0.937× [0.912, 0.984] | 18,579 → 18,029 | 1.010× [0.970, 1.026] | 13,142 |
| Commit | ms | 19,193 → 17,975 | 0.937× [0.912, 0.984] | 18,579 → 18,029 | 1.010× [0.970, 1.026] | 7,055 |
| Caricamento con tutte le fasi previste | ms | 49,830 → 47,909 | 0.943× [0.941, 1.019] | 70,919 → 75,895 | 1.027× [1.013, 1.071] | 42,981 |
| Righe, tutte le fasi previste | righe/s | 200.684,2 → 208.730,7 | 1.060× [0.981, 1.062] | 141.005,1 → 131.760,5 | 0.973× [0.934, 0.987] | 232.663,4 |
| Consolidamento | ms | — | — | 24,100 → 25,966 | 1.117× [0.993, 1.124] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 431.667,10 → 415.178,94 | 0.942× [0.934, 1.431] | 358.268,84 → 545.434,71 | 1.424× [1.077, 1.614] | 76.141,75 |
| Caricamento durevole | ms | 49,830 → 47,909 | 0.943× [0.941, 1.019] | 47,797 → 49,929 | 1.024× [0.985, 1.045] | 42,981 |
| Righe durevoli | righe/s | 200.684,2 → 208.730,7 | 1.060× [0.981, 1.062] | 209.216,9 → 200.283,1 | 0.977× [0.957, 1.016] | 232.663,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 49.545,18 → 51.085,57 | 1.031× [1.017, 1.099] | 49.751,24 → 43.180,88 | 0.868× [0.857, 1.021] | 54.421,18 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 368.080,09 → 328.795,95 | 0.917× [0.893, 0.960] | 379.766,06 → 315.796,12 | 0.852× [0.810, 0.982] | 3.145,40 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 228.143,82 → 262.577,46 | 1.124× [1.002, 1.151] | 262.577,46 → 256.963,72 | 0.987× [0.968, 0.992] | 764,78 |
| Caricamento SQL | ms | 31,444 → 30,147 | 0.959× [0.948, 1.042] | 29,304 → 30,879 | 1.023× [0.969, 1.092] | 29,752 |
| Righe caricate | righe/s | 318.021,1 → 331.703,8 | 1.043× [0.960, 1.055] | 341.256,2 → 323.840,3 | 0.978× [0.916, 1.032] | 336.109,5 |
| Apertura e DDL | ms | 22,154 → 19,860 | 0.896× [0.877, 1.103] | 22,040 → 20,371 | 0.920× [0.894, 1.137] | 9,308 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 322.580,65 → 289.151,05 | 1.005× [0.896, 1.022] | 303.785,16 → 267.265,34 | 1.005× [0.784, 1.100] | 47.828,12 |
| Riapertura | µs | 251,292 → 238,209 | 0.947× [0.913, 0.990] | 237,292 → 230,916 | 0.957× [0.948, 0.988] | 711,791 |
| Transazione con rollback | µs | 49,334 → 47,792 | 1.018× [0.927, 1.030] | 45,291 → 43,375 | 0.958× [0.933, 1.029] | 17,667 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.350,60 → 26.525,06 | 1.010× [0.960, 1.015] | 26.002,26 → 27.100,27 | 1.042× [0.951, 1.056] | 7.314,85 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 82,792 → 86,584 | 1.046× [0.981, 1.091] | 76,042 → 86,083 | 1.097× [1.091, 1.144] | 27,708 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,417 → 1,334 | 0.941× [0.632, 1.062] | 2,958 → 1,125 | 0.761× [0.370, 0.782] | 12,791 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,042 → 0,875 | 0.840× [0.750, 1.092] | 1 → 0,875 | 0.875× [0.827, 0.961] | 12,500 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 5,208 → 5,041 | 0.965× [0.931, 1.000] | 5,208 → 4,916 | 0.952× [0.880, 1.017] | 14,208 |
| Equi-JOIN · prima chiamata | µs | 71,959 → 72,375 | 0.987× [0.759, 1.170] | 70,833 → 69,958 | 0.988× [0.822, 1.018] | 41,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,625 → 16,709 | 0.852× [0.842, 0.994] | 15,042 → 16,125 | 1.103× [0.894, 1.271] | 18,625 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,292 → 14,041 | 1.056× [0.981, 1.060] | 13,333 → 13,417 | 1.000× [0.976, 1.048] | 15,750 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,208 → 30,250 | 0.939× [0.850, 1.025] | 35,583 → 38,458 | 1.046× [0.866, 1.097] | 20,791 |
| SUM filtrata · prima chiamata | µs | 775,583 → 783 | 1.010× [1.008, 1.013] | 749,667 → 778,042 | 1.046× [1.012, 1.049] | 332,709 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,667 → 1,666 | 1.054× [0.999, 1.194] | 1,667 → 1,708 | 1.000× [0.976, 1.175] | 317,625 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,416 → 1,541 | 1.088× [1.059, 1.152] | 1,500 → 1,542 | 1.028× [0.919, 1.056] | 316,083 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,917 → 6,708 | 1.013× [0.946, 1.118] | 6,541 → 8,750 | 1.064× [0.995, 1.382] | 319,042 |
| GROUP BY COUNT · prima chiamata | ms | 1,677 → 1,664 | 0.997× [0.987, 1.005] | 1,613 → 1,660 | 1.014× [0.993, 1.037] | 1,367 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.945× [0.945, 0.972] | 0,003 → 0,003 | 1.030× [0.985, 1.076] | 1,305 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.033× [1.000, 1.033] | 0,003 → 0,003 | 0.984× [0.953, 1.032] | 1,301 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,008 | 0.994× [0.990, 1.011] | 0,008 → 0,008 | 1.027× [0.990, 1.089] | 1,317 |
| Ricerca puntuale · prima chiamata | µs | 53,125 → 44,291 | 0.819× [0.818, 0.878] | 113,375 → 105,916 | 0.927× [0.908, 0.934] | 36,917 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,333 → 2,666 | 1.059× [0.984, 1.143] | 2,333 → 2,500 | 0.984× [0.929, 1.132] | 20,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,959 → 2,166 | 1.079× [1.042, 1.130] | 2,084 → 2,042 | 0.980× [0.925, 1.105] | 18,625 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,458 → 5,750 | 0.890× [0.795, 1.014] | 6,750 → 6,125 | 0.994× [0.874, 1.007] | 23,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 183,250 → 171,625 | 0.979× [0.845, 0.990] | 275,333 → 268,584 | 0.975× [0.961, 0.980] | 168,291 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,583 → 34,958 | 1.035× [1.023, 1.066] | 33,416 → 34,292 | 1.026× [1.009, 1.084] | 135,625 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,834 → 31,584 | 0.984× [0.966, 1.009] | 32,250 → 31,542 | 0.978× [0.952, 1.124] | 133,584 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 56,708 → 52 | 0.922× [0.907, 0.977] | 57,667 → 51,666 | 0.896× [0.868, 0.971] | 141,166 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,891 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11 → 10,938 | 0.997× [0.993, 1.003] | 10,984 → 11 | 1.001× [1.001, 1.003] | 7,984 |
| Picco RSS, consolidamento | MiB | — | — | 12,766 → 12,766 | 1.002× [0.998, 1.006] | — |
| Picco RSS, caricamento sql | MiB | 7,656 → 7,594 | 0.998× [0.992, 1.002] | 7,656 → 7,641 | 1.006× [0.998, 1.006] | 7,984 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,891 → 2,891 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 303,10 → 303,10 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,469 → 6,516 | 1.007× [0.998, 1.010] | 6,469 → 6,516 | 1.005× [1.005, 1.007] | 6,516 |
| Picco RSS | MiB | 12,281 → 12,188 | 0.992× [0.990, 0.994] | 14,078 → 14,109 | 1.004× [0.997, 1.006] | 8,781 |
| Picco RSS, riapertura | MiB | 12,281 → 12,188 | 0.992× [0.990, 0.994] | 14,078 → 14,094 | 1.003× [0.997, 1.006] | 8,688 |
| Picco RSS, transazione con rollback | MiB | 12,266 → 12,156 | 0.991× [0.991, 0.994] | 14,062 → 14,062 | 1.002× [0.996, 1.006] | 8,656 |
| RSS corrente | MiB | 12,281 → 12,188 | 0.992× [0.990, 0.994] | 14,078 → 14,109 | 1.004× [0.997, 1.006] | 8,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,935 → 3,882 | 0.986× [0.986, 0.986] | 3,961 → 3,934 | 0.993× [0.993, 0.993] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,499 → 2,464 | 0.986× [0.986, 0.986] | 5,002 → 4,968 | 0.993× [0.993, 0.993] | 0,828 |
| Potenza media attribuita | W | 0,7406 → 0,7750 | 1.032× [1.001, 1.085] | 0,7432 → 0,7336 | 0.987× [0.955, 1.015] | 1,0472 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 39 → 39 | 1.000× [0.975, 1.158] | 62 → 62 | 1.000× [0.909, 1.032] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.247,60 → 4.127,20 | 0.972× [0.952, 1.025] | 5.337,10 → 5.531,70 | 1.016× [0.986, 1.056] | 4.771,20 |
| CPU di sistema | ms | 7,874 → 7,641 | 0.970× [0.962, 1.057] | 12,796 → 12,930 | 1.014× [0.995, 1.032] | 6,345 |
| CPU totale | ms | 42,476 → 41,272 | 0.972× [0.952, 1.025] | 53,371 → 55,317 | 1.016× [0.986, 1.056] | 47,712 |
| CPU utente | ms | 34,539 → 33,330 | 0.975× [0.948, 1.017] | 40,842 → 42,187 | 1.023× [0.977, 1.063] | 41,396 |
| Occupazione CPU del processo | % | 55,91 → 56,51 | 1.044× [0.966, 1.051] | 54,97 → 56,25 | 1.024× [0.940, 1.028] | 74,03 |
| RSS corrente a fine telemetria | MiB | 12,281 → 12,188 | 0.992× [0.990, 0.994] | 14,078 → 14,109 | 1.004× [0.997, 1.006] | 8,766 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,719 → 5,641 | 0.986× [0.986, 0.986] | 11,449 → 11,371 | 0.993× [0.993, 0.993] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 76,325 → 77,987 | 1.005× [1.001, 1.066] | 117,906 → 114,009 | 0.967× [0.947, 1.001] | 29,395 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 56,262 → 56,138 | 1.004× [0.987, 1.013] | 72,166 → 73,172 | 1.007× [1.001, 1.014] | 67,554 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.626,23 → 5.613,82 | 1.004× [0.987, 1.013] | 7.216,56 → 7.317,22 | 1.007× [1.001, 1.014] | 6.755,39 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 443 → 436 | 0.984× [0.982, 0.989] | 557 → 559 | 1.007× [0.995, 1.009] | 223 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,281 → 12,188 | 0.992× [0.990, 0.994] | 14,078 → 14,109 | 1.004× [0.997, 1.006] | 8,781 |
| Intervallo wall della telemetria | ms | 74,927 → 72,328 | 0.981× [0.925, 0.985] | 97,105 → 99,738 | 1.027× [0.992, 1.048] | 64,451 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 75,441 → 68,428 | 0.906× [0.872, 0.970] | 74,248 → 74,540 | 1.001× [0.965, 1.041] | 30,906 |
| Commit | ms | 75,441 → 68,428 | 0.906× [0.872, 0.970] | 74,248 → 74,540 | 1.001× [0.965, 1.041] | 9,843 |
| Caricamento con tutte le fasi previste | ms | 364,895 → 358,663 | 0.986× [0.983, 1.001] | 510,171 → 517,913 | 1.034× [0.984, 1.041] | 352,182 |
| Righe, tutte le fasi previste | righe/s | 274.051,2 → 278.813,4 | 1.014× [0.999, 1.017] | 196.012,9 → 193.082,7 | 0.967× [0.961, 1.016] | 283.943,9 |
| Consolidamento | ms | — | — | 153,187 → 152,118 | 1.013× [0.892, 1.104] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 355.063,20 → 545.494,22 | 1.264× [1.059, 1.869] | 329.684,82 → 353.982,30 | 1.137× [1.026, 1.194] | 514,03 |
| Caricamento durevole | ms | 364,895 → 358,663 | 0.986× [0.983, 1.001] | 359,950 → 365,794 | 1.024× [1.007, 1.052] | 352,182 |
| Righe durevoli | righe/s | 274.051,2 → 278.813,4 | 1.014× [0.999, 1.017] | 277.816,4 → 273.377,7 | 0.977× [0.950, 0.993] | 283.943,9 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 50.021,51 → 53.097,16 | 1.061× [1.054, 1.065] | 52.747,07 → 53.310,02 | 0.958× [0.956, 1.056] | 51.836,03 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 227.717,81 → 219.770,56 | 0.984× [0.945, 1.206] | 264.914,70 → 190.483,45 | 0.727× [0.594, 1.013] | 189,86 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 229.011,13 → 239.992,32 | 1.048× [0.971, 1.223] | 242.400,74 → 238.106,58 | 0.982× [0.924, 1.135] | 50,80 |
| Caricamento SQL | ms | 289,376 → 290,234 | 1.009× [1.003, 1.015] | 285,702 → 294,109 | 1.039× [1.009, 1.055] | 321,276 |
| Righe caricate | righe/s | 345.571,7 → 344.549,0 | 0.991× [0.985, 0.997] | 350.014,5 → 340.009,7 | 0.962× [0.948, 0.991] | 311.258,7 |
| Apertura e DDL | ms | 21,343 → 21,163 | 0.908× [0.890, 1.081] | 22,380 → 22,657 | 1.001× [1.000, 1.114] | 9,938 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 259.740,26 → 281.706,01 | 1.113× [0.838, 1.129] | 329.641,35 → 271.488,30 | 0.821× [0.758, 1.055] | 45.923,80 |
| Riapertura | µs | 272,750 → 260,084 | 0.982× [0.873, 1.051] | 268,417 → 265,542 | 1.068× [0.915, 1.097] | 849,542 |
| Transazione con rollback | µs | 58,958 → 51,250 | 0.889× [0.749, 1.142] | 61,792 → 56,292 | 0.905× [0.805, 1.208] | 25,459 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.180,26 → 27.179,97 | 1.007× [0.925, 1.169] | 26.379,38 → 25.466,81 | 0.927× [0.927, 1.014] | 7.263,47 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,120 → 0,090 | 0.769× [0.570, 1.010] | 0,108 → 0,106 | 1.020× [0.817, 1.328] | 2,474 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,000958 | 0.741× [0.687, 1.070] | 0,001 → 0,001 | 1.032× [0.467, 1.059] | 1,940 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000875 | 0.799× [0.778, 0.955] | 0,001 → 0,001 | 1.042× [0.923, 1.045] | 1,911 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.948× [0.646, 0.984] | 0,006 → 0,005 | 0.895× [0.739, 0.965] | 1,985 |
| Equi-JOIN · prima chiamata | µs | 73,833 → 60,792 | 0.839× [0.748, 1.061] | 69,208 → 71,209 | 1.072× [0.843, 1.258] | 44,792 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,291 → 16,459 | 0.952× [0.900, 0.957] | 16,750 → 16,333 | 0.950× [0.947, 1.189] | 20,209 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,167 → 13,667 | 1.040× [1.025, 1.058] | 13,291 → 15,209 | 1.155× [1.119, 1.174] | 15,125 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,708 → 27,750 | 0.869× [0.773, 0.952] | 32,459 → 28,667 | 0.890× [0.848, 1.009] | 22,375 |
| SUM filtrata · prima chiamata | ms | 8,243 → 7,752 | 0.942× [0.905, 1.030] | 7,606 → 7,779 | 1.028× [0.939, 1.076] | 5,312 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.089× [1.050, 1.316] | 0,002 → 0,002 | 1.100× [1.077, 1.237] | 5,261 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 → 0,002 | 1.118× [0.921, 1.176] | 0,001 → 0,002 | 1.188× [1.091, 1.219] | 5,252 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,015 → 0,012 | 0.803× [0.742, 0.863] | 0,012 → 0,018 | 1.466× [0.932, 1.995] | 5,286 |
| GROUP BY COUNT · prima chiamata | ms | 8,385 → 8,013 | 0.956× [0.930, 1.036] | 7,676 → 7,315 | 0.994× [0.934, 1.014] | 19,997 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.015× [0.907, 1.062] | 0,003 → 0,003 | 1.045× [0.985, 1.045] | 19,666 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.047× [0.951, 1.064] | 0,003 → 0,003 | 1.000× [0.984, 1.033] | 19,567 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,010 | 0.916× [0.863, 1.004] | 0,009 → 0,009 | 0.991× [0.766, 1.155] | 19,999 |
| Ricerca puntuale · prima chiamata | µs | 58,542 → 44,500 | 0.799× [0.663, 0.898] | 116,875 → 108,542 | 0.834× [0.825, 1.017] | 57,542 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,750 → 2,667 | 0.879× [0.628, 1.255] | 2,292 → 2,709 | 1.196× [1.127, 1.250] | 20,792 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,166 → 2,083 | 0.961× [0.923, 1.041] | 1,959 → 2,208 | 1.128× [1.104, 1.169] | 18,167 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,667 → 6,250 | 0.894× [0.862, 1.064] | 6,375 → 5,792 | 0.952× [0.542, 0.987] | 26,417 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 172,167 → 161,459 | 0.938× [0.787, 1.136] | 273,834 → 255,542 | 0.980× [0.879, 1.036] | 169,083 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,042 → 34,167 | 1.033× [1.028, 1.131] | 33,500 → 36,291 | 1.083× [1.072, 1.092] | 138,042 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,541 → 31,917 | 1.017× [0.995, 1.049] | 31,750 → 33,959 | 1.075× [1.052, 1.076] | 133,583 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 52,583 → 48,959 | 0.931× [0.539, 1.222] | 56,042 → 52,583 | 0.994× [0.873, 1.012] | 147,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 26,031 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,406 → 13,391 | 1.002× [0.994, 1.003] | 13,375 → 13,344 | 0.998× [0.997, 0.998] | 9,344 |
| Picco RSS, consolidamento | MiB | — | — | 14,219 → 14,219 | 1.000× [0.999, 1.000] | — |
| Picco RSS, caricamento sql | MiB | 7,625 → 7,609 | 1.004× [0.990, 1.010] | 7,625 → 7,594 | 0.996× [0.994, 1.002] | 9,344 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 26,031 → 26,031 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 272,96 → 272,96 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,484 → 6,516 | 1.005× [1.000, 1.007] | 6,469 → 6,531 | 1.010× [1.007, 1.010] | 6,547 |
| Picco RSS | MiB | 14,641 → 14,625 | 0.999× [0.995, 1.005] | 15,531 → 15,547 | 1.001× [1.001, 1.002] | 11,688 |
| Picco RSS, riapertura | MiB | 14,641 → 14,625 | 0.999× [0.995, 1.005] | 15,516 → 15,547 | 1.002× [1.001, 1.002] | 11,688 |
| Picco RSS, transazione con rollback | MiB | 14,625 → 14,578 | 0.999× [0.994, 1.003] | 15,516 → 15,531 | 1.001× [1.000, 1.001] | 11,641 |
| RSS corrente | MiB | 14,641 → 14,625 | 0.999× [0.995, 1.005] | 15,531 → 15,547 | 1.001× [1.001, 1.002] | 11,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,125 → 5,119 | 0.999× [0.999, 0.999] | 5,146 → 5,143 | 0.999× [0.999, 0.999] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,897 → 2,893 | 0.999× [0.999, 0.999] | 5,852 → 5,849 | 0.999× [0.999, 0.999] | 0,885 |
| Potenza media attribuita | W | 1,2508 → 1,2755 | 1.021× [1.008, 1.026] | 1,2034 → 1,1990 | 0.976× [0.962, 1.026] | 1,2784 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 64 → 62 | 0.969× [0.932, 0.983] | 141 → 155 | 1.099× [0.774, 1.143] | 33 |
| CPU totale per riga logica del carico | ns/riga | 3.641,63 → 3.611,96 | 0.990× [0.978, 1.020] | 4.969,02 → 5.032,30 | 1.033× [0.982, 1.039] | 5.095,27 |
| CPU di sistema | ms | 59,775 → 52,777 | 0.876× [0.762, 0.995] | 113,058 → 112,345 | 1.028× [0.831, 1.152] | 80,827 |
| CPU totale | ms | 364,163 → 361,196 | 0.990× [0.978, 1.020] | 496,902 → 503,230 | 1.033× [0.982, 1.039] | 509,527 |
| CPU utente | ms | 304,477 → 311,334 | 1.020× [1.013, 1.025] | 386,297 → 391,875 | 1.027× [1.010, 1.034] | 429,129 |
| Occupazione CPU del processo | % | 89,69 → 90,86 | 1.014× [0.998, 1.017] | 89,96 → 89,79 | 0.998× [0.990, 1.006] | 96,17 |
| RSS corrente a fine telemetria | MiB | 14,641 → 14,625 | 0.999× [0.995, 1.005] | 15,531 → 15,547 | 1.001× [1.001, 1.002] | 11,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,301 → 66,223 | 0.999× [0.999, 0.999] | 133,945 → 133,867 | 0.999× [0.999, 0.999] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 163,289 → 166,095 | 1.019× [0.993, 1.026] | 242,489 → 239,373 | 0.967× [0.959, 1.016] | 37,975 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 509,091 → 511,762 | 1.005× [0.995, 1.014] | 665,072 → 668,412 | 1.008× [1.003, 1.009] | 679,948 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.090,91 → 5.117,62 | 1.005× [0.995, 1.014] | 6.650,72 → 6.684,12 | 1.008× [1.003, 1.009] | 6.799,48 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 593 → 592 | 0.998× [0.992, 1.009] | 650 → 651 | 1.002× [1.002, 1.003] | 411 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,641 → 14,625 | 0.999× [0.995, 1.005] | 15,531 → 15,547 | 1.001× [1.001, 1.002] | 11,688 |
| Intervallo wall della telemetria | ms | 406,033 → 398,704 | 0.980× [0.974, 1.006] | 552,378 → 559,240 | 1.033× [0.983, 1.042] | 533,143 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 586,487 → 603,752 | 1.029× [0.890, 1.048] | 586,723 → 598,985 | 1.021× [1.004, 1.031] | 114,562 |
| Commit | ms | 586,487 → 603,752 | 1.029× [0.890, 1.048] | 586,723 → 598,985 | 1.021× [1.004, 1.031] | 9,054 |
| Caricamento con tutte le fasi previste | s | 3,410 → 3,477 | 1.000× [0.994, 1.026] | 4,819 → 4,894 | 1.016× [1.010, 1.018] | 3,315 |
| Righe, tutte le fasi previste | righe/s | 293.253,5 → 287.586,9 | 1.000× [0.974, 1.006] | 207.493,4 → 204.314,1 | 0.985× [0.982, 0.990] | 301.684,6 |
| Consolidamento | s | — | — | 1,427 → 1,423 | 0.995× [0.993, 1.019] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 372.633,78 → 528.652,99 | 1.376× [1.243, 1.660] | 346.812,79 → 550.539,53 | 1.442× [0.866, 1.587] | 42,19 |
| Caricamento durevole | s | 3,410 → 3,477 | 1.000× [0.994, 1.026] | 3,386 → 3,467 | 1.024× [1.006, 1.029] | 3,315 |
| Righe durevoli | righe/s | 293.253,5 → 287.586,9 | 1.000× [0.974, 1.006] | 295.318,6 → 288.437,7 | 0.976× [0.972, 0.994] | 301.684,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.562,88 → 52.038,88 | 1.094× [0.935, 1.173] | 50.021,01 → 50.611,90 | 1.024× [1.012, 1.028] | 52.700,92 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 113.311,88 → 112.887,20 | 1.033× [0.758, 1.066] | 112.463,17 → 116.165,61 | 1.033× [0.919, 1.051] | 16,67 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 124.610,59 → 131.292,18 | 0.970× [0.925, 1.476] | 100.506,55 → 105.172,38 | 1.046× [0.972, 1.307] | 4,69 |
| Caricamento SQL | s | 2,816 → 2,873 | 1.016× [0.993, 1.022] | 2,798 → 2,868 | 1.025× [1.007, 1.028] | 3,201 |
| Righe caricate | righe/s | 355.083,2 → 348.012,8 | 0.984× [0.979, 1.007] | 357.354,2 → 348.679,0 | 0.976× [0.972, 0.993] | 312.363,0 |
| Apertura e DDL | ms | 22,400 → 22,978 | 1.104× [0.966, 1.180] | 22,504 → 24,032 | 0.963× [0.956, 1.101] | 10,391 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 311.681,84 → 197.698,79 | 0.634× [0.447, 1.705] | 215.063,01 → 243.403,76 | 1.083× [0.791, 1.546] | 47.132,91 |
| Riapertura | ms | 0,384 → 0,372 | 0.959× [0.947, 0.982] | 0,390 → 0,400 | 0.968× [0.949, 1.132] | 1,012 |
| Transazione con rollback | µs | 75,083 → 67,917 | 0.905× [0.809, 1.117] | 70,958 → 65,500 | 0.923× [0.855, 0.971] | 23,917 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.591,52 → 25.162,42 | 0.917× [0.823, 0.953] | 28.735,63 → 26.155,14 | 0.911× [0.868, 0.989] | 7.142,02 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,126 → 0,120 | 0.929× [0.803, 1.026] | 0,115 → 0,123 | 1.063× [1.033, 1.117] | 24,560 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.706× [0.688, 0.941] | 0,001 → 0,001 | 1.067× [1.041, 1.087] | 23,698 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000875 | 0.826× [0.808, 0.840] | 0,000875 → 0,000875 | 1.050× [1.000, 1.191] | 23,665 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.810× [0.797, 1.032] | 0,009 → 0,005 | 0.560× [0.482, 1.343] | 23,765 |
| Equi-JOIN · prima chiamata | µs | 74,541 → 78,208 | 1.008× [1.003, 1.113] | 73,500 → 73,875 | 1.003× [0.978, 1.030] | 40,291 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,500 → 16,792 | 0.861× [0.716, 1.110] | 17,709 → 17,417 | 1.005× [0.941, 1.045] | 19,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,583 → 13,625 | 1.028× [0.973, 1.032] | 13,375 → 15,125 | 1.143× [1.031, 1.145] | 15,708 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 29,833 → 29,208 | 0.965× [0.761, 1.174] | 35,791 → 32,042 | 0.864× [0.738, 0.895] | 22 |
| SUM filtrata · prima chiamata | ms | 82,345 → 85,149 | 1.013× [0.996, 1.075] | 73,105 → 76,446 | 1.053× [0.958, 1.078] | 60,392 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.049× [1.027, 1.557] | 0,002 → 0,002 | 0.951× [0.867, 1.089] | 60,084 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,001 | 0.922× [0.919, 1.303] | 0,002 → 0,002 | 0.948× [0.922, 1.055] | 59,876 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,037 → 0,037 | 0.965× [0.927, 1.051] | 0,037 → 0,036 | 0.982× [0.956, 1.107] | 60,277 |
| GROUP BY COUNT · prima chiamata | ms | 89,107 → 91,901 | 1.016× [0.968, 1.074] | 79,692 → 78,599 | 0.986× [0.948, 1.046] | 213,061 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.000× [1.000, 1.045] | 0,003 → 0,003 | 1.029× [0.920, 1.056] | 212,483 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.969× [0.968, 1.099] | 0,003 → 0,003 | 1.096× [0.969, 1.096] | 211,565 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,029 → 0,026 | 1.031× [0.785, 1.085] | 0,038 → 0,031 | 0.786× [0.687, 0.962] | 215,219 |
| Ricerca puntuale · prima chiamata | µs | 93,166 → 78,125 | 0.856× [0.831, 0.937] | 163,625 → 144,375 | 0.880× [0.828, 0.893] | 90,833 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 → 2,291 | 1.000× [0.786, 1.241] | 2,292 → 2,667 | 1.065× [0.945, 1.207] | 19,875 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,042 → 2,083 | 1.042× [0.887, 1.122] | 2,125 → 2,084 | 1.000× [0.941, 1.088] | 18,584 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,750 → 16 | 2.370× [0.527, 3.261] | 9,333 → 6,917 | 0.821× [0.465, 0.949] | 24,750 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 203,708 → 193,875 | 0.960× [0.871, 1.050] | 373,833 → 345,333 | 0.924× [0.893, 1.026] | 175,708 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,292 → 35,083 | 1.061× [1.035, 1.073] | 32,917 → 35,833 | 1.084× [1.057, 1.100] | 138,041 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,833 → 31,833 | 1.000× [0.988, 1.013] | 31,584 → 31,792 | 1.009× [1.007, 1.104] | 136 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 41,125 → 60,291 | 1.345× [1.087, 1.795] | 42,750 → 51,333 | 1.255× [0.915, 1.370] | 147,541 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 272,109 → 272,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 13,516 → 13,484 | 0.995× [0.994, 0.998] | 13,484 → 13,422 | 0.995× [0.995, 0.995] | 9,484 |
| Picco RSS, consolidamento | MiB | — | — | 13,891 → 13,812 | 0.994× [0.992, 0.997] | — |
| Picco RSS, caricamento sql | MiB | 7,672 → 7,625 | 0.990× [0.988, 0.994] | 7,625 → 7,578 | 0.994× [0.994, 0.994] | 9,484 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 259,734 → 259,734 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,10 → 136,10 | 1.000× [1.000, 1.000] | 272,35 → 272,35 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,500 → 6,500 | 1.000× [1.000, 1.002] | 6,469 → 6,516 | 1.007× [1.002, 1.007] | 6,531 |
| Picco RSS | MiB | 14,734 → 14,734 | 1.000× [0.995, 1.004] | 15,219 → 15,281 | 1.004× [0.992, 1.007] | 11,875 |
| Picco RSS, riapertura | MiB | 14,734 → 14,719 | 0.999× [0.995, 1.004] | 15,203 → 15,281 | 1.005× [0.992, 1.007] | 11,875 |
| Picco RSS, transazione con rollback | MiB | 14,719 → 14,688 | 0.998× [0.995, 1.003] | 15,188 → 15,250 | 1.004× [0.992, 1.006] | 11,875 |
| RSS corrente | MiB | 14,734 → 14,734 | 1.000× [0.995, 1.004] | 15,219 → 15,281 | 1.004× [0.992, 1.007] | 11,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,187 → 5,186 | 1.000× [1.000, 1.000] | 5,185 → 5,184 | 1.000× [0.991, 1.007] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,883 → 5,883 | 1.000× [0.991, 1.007] | 0,881 |
| Potenza media attribuita | W | 1,3677 → 1,3523 | 0.998× [0.986, 1.008] | 1,2854 → 1,2843 | 0.989× [0.987, 0.999] | 1,3052 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 106 → 98 | 0.896× [0.400, 0.990] | 679 → 683 | 0.969× [0.953, 1.006] | 74 |
| CPU totale per riga logica del carico | ns/riga | 3.578,28 → 3.656,00 | 1.003× [0.992, 1.030] | 4.906,39 → 4.982,10 | 1.015× [1.013, 1.018] | 5.100,97 |
| CPU di sistema | s | 0,508 → 0,548 | 1.081× [0.900, 1.115] | 1,096 → 1,111 | 1.016× [1.011, 1.030] | 0,757 |
| CPU totale | s | 3,578 → 3,656 | 1.003× [0.992, 1.030] | 4,906 → 4,982 | 1.015× [1.013, 1.018] | 5,101 |
| CPU utente | s | 3,043 → 3,107 | 1.008× [0.986, 1.022] | 3,820 → 3,871 | 1.017× [1.009, 1.019] | 4,340 |
| Occupazione CPU del processo | % | 98,48 → 98,38 | 0.999× [0.999, 1.004] | 97,73 → 97,80 | 1.001× [1.000, 1.002] | 99,40 |
| RSS corrente a fine telemetria | MiB | 14,734 → 14,734 | 1.000× [0.995, 1.004] | 15,219 → 15,281 | 1.004× [0.992, 1.007] | 11,766 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,657 | 1.000× [1.000, 1.000] | 1,315 → 1,315 | 1.000× [0.991, 1.007] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 185,274 → 181,535 | 0.996× [0.975, 1.007] | 267,637 → 261,946 | 0.982× [0.978, 0.995] | 39,281 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,971 → 5,010 | 1.002× [1.001, 1.011] | 6,484 → 6,526 | 1.006× [0.999, 1.012] | 6,702 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.971,31 → 5.009,55 | 1.002× [1.001, 1.011] | 6.483,92 → 6.525,54 | 1.006× [0.999, 1.012] | 6.702,50 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 599 → 599 | 1.000× [0.993, 1.007] | 630 → 634 | 1.006× [0.988, 1.011] | 426 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,734 → 14,734 | 1.000× [0.995, 1.004] | 15,219 → 15,281 | 1.004× [0.992, 1.007] | 11,875 |
| Intervallo wall della telemetria | s | 3,634 → 3,708 | 1.004× [0.993, 1.026] | 5,031 → 5,097 | 1.013× [1.012, 1.018] | 5,135 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 79,81 → 80,45 | 1.015× [1.008, 1.036] | 82,20 → 83,61 | 1.006× [0.986, 1.017] | 86,71 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 525,60 → 504,68 | 0.957× [0.934, 0.980] | 527,50 → 497,79 | 0.986× [0.930, 1.004] | 45.183,26 |
| DELETE batch · frequenza di servizio | op/s | 69,29 → 69,12 | 1.007× [0.998, 1.028] | 71,13 → 71,44 | 1.004× [0.986, 1.006] | 86,53 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 80,16 → 80,24 | 1.011× [0.992, 1.017] | 82,50 → 83,38 | 1.028× [1.011, 1.034] | 85,99 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 681,45 → 676,48 | 1.008× [0.983, 1.022] | 724,80 → 696,76 | 0.972× [0.951, 0.975] | 16.227,51 |
| INSERT batch · frequenza di servizio | op/s | 71,80 → 71,56 | 1.011× [0.991, 1.017] | 74,06 → 74,38 | 1.022× [1.004, 1.027] | 85,53 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,00 → 81,60 | 1.020× [1.017, 1.027] | 82,24 → 83,67 | 0.986× [0.982, 1.042] | 84,79 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 517,93 → 548,66 | 1.087× [0.982, 1.102] | 539,21 → 573,36 | 1.010× [0.996, 1.071] | 27.260,34 |
| UPDATE batch · frequenza di servizio | op/s | 69,34 → 71,15 | 1.026× [1.015, 1.037] | 71,51 → 71,93 | 0.989× [0.984, 1.046] | 84,49 |
| Consolidamento | ms | 0 → 0 | — | 13,975 → 12,958 | 0.991× [0.924, 0.999] | 0 |
| Commit in preparazione | ms | 13,877 → 12,254 | 0.944× [0.723, 1.002] | 12,192 → 12,232 | 1.003× [0.846, 1.009] | 8,703 |
| Caricamento in preparazione | ms | 1,185 → 0,944 | 1.000× [0.781, 1.071] | 0,912 → 0,957 | 1.080× [0.856, 1.215] | 0,511 |
| Preparazione | ms | 35,766 → 33,990 | 0.951× [0.927, 1.020] | 48,095 → 48,981 | 1.018× [0.921, 1.057] | 18,690 |
| Apertura e schema in preparazione | ms | 21,524 → 20,873 | 1.027× [0.923, 1.118] | 21,789 → 21,899 | 1.044× [0.953, 1.127] | 9,240 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 88,02 → 86,64 | 0.984× [0.974, 1.005] | 90,80 → 89,63 | 0.987× [0.965, 1.011] | 85,30 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 581,67 → 622,98 | 1.052× [0.897, 1.128] | 576,19 → 602,29 | 0.983× [0.915, 1.088] | 83.053,86 |
| DELETE singolo · frequenza di servizio | op/s | 76,63 → 75,98 | 0.992× [0.989, 0.993] | 78,44 → 76,60 | 0.977× [0.967, 1.022] | 85,20 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 86,23 → 88,41 | 1.008× [0.977, 1.036] | 86,80 → 88,01 | 1.007× [0.965, 1.016] | 86,24 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 631,26 → 677,23 | 1.073× [0.994, 1.108] | 650,44 → 643,18 | 0.942× [0.856, 1.030] | 65.021,24 |
| INSERT singolo · frequenza di servizio | op/s | 75,83 → 77,64 | 1.006× [0.987, 1.044] | 76,20 → 75,99 | 0.999× [0.950, 1.017] | 86,11 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 88,48 → 86,73 | 0.976× [0.967, 1.061] | 89,39 → 88,52 | 0.994× [0.990, 1.015] | 85,20 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 631,61 → 609,54 | 0.968× [0.953, 0.988] | 633,53 → 612,26 | 0.973× [0.930, 0.982] | 52.204,63 |
| UPDATE singolo · frequenza di servizio | op/s | 77,61 → 75,92 | 0.977× [0.965, 1.049] | 78,36 → 77,40 | 0.992× [0.988, 1.004] | 85,05 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,959 → 14,003 | 0.998× [0.974, 1.027] | 13,881 → 13,881 | 1.002× [0.997, 1.003] | 10,973 |
| DELETE batch · P95 | ms | 17,530 → 16,646 | 0.957× [0.950, 0.986] | 17,397 → 16,381 | 0.955× [0.942, 1.001] | 13,154 |
| DELETE batch · P99 | ms | 19,626 → 18,017 | 0.918× [0.861, 0.991] | 17,990 → 17,433 | 0.981× [0.918, 1.003] | 17,199 |
| DELETE batch · minimo dei campioni | ms | 10,677 → 10,817 | 1.018× [0.916, 1.088] | 10,624 → 10,786 | 1.085× [0.998, 1.094] | 9,892 |
| DELETE batch · massimo dei campioni | ms | 20,542 → 18,547 | 0.913× [0.903, 0.989] | 19,074 → 17,608 | 0.926× [0.759, 1.008] | 18,076 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,412 → 12,430 | 0.997× [0.973, 1.001] | 12,126 → 11,992 | 1.006× [0.989, 1.008] | 10,951 |
| DELETE batch, commit e checkpoint · P95 | ms | 14,817 → 14,080 | 0.950× [0.950, 0.961] | 14,487 → 13,633 | 0.970× [0.915, 1.008] | 13,131 |
| DELETE batch, commit e checkpoint · P99 | ms | 17,018 → 15,575 | 0.929× [0.812, 0.987] | 16,193 → 14,504 | 0.901× [0.809, 0.999] | 17,179 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 9,105 → 9,252 | 1.074× [0.896, 1.112] | 8,518 → 9,213 | 1.092× [1.082, 1.099] | 9,867 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 17,531 → 16,135 | 0.963× [0.920, 0.990] | 17,398 → 14,620 | 0.840× [0.769, 1.002] | 18,044 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | ms | 1,656 → 1,770 | 1.069× [0.938, 1.131] | 1,674 → 1,792 | 1.071× [1.018, 1.098] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 3,009 → 3,047 | 1.011× [0.989, 1.015] | 3,002 → 2,996 | 0.996× [0.980, 1.023] | 0,027 |
| DELETE batch, esecuzione · P99 | ms | 3,118 → 3,074 | 0.979× [0.960, 0.995] | 3,091 → 3,089 | 0.999× [0.997, 1.035] | 0,029 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,066 → 1,056 | 0.988× [0.986, 1.034] | 1,027 → 1,065 | 1.037× [0.892, 1.192] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 3,163 → 3,151 | 0.996× [0.879, 1.056] | 3,106 → 3,128 | 0.997× [0.937, 1.036] | 0,030 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 13,898 → 13,950 | 1.000× [0.943, 1.004] | 13,073 → 13,073 | 0.998× [0.992, 1.000] | 11,025 |
| INSERT batch · P95 | ms | 15,952 → 15,946 | 1.009× [0.958, 1.046] | 15,763 → 15,177 | 0.987× [0.956, 1.002] | 12,831 |
| INSERT batch · P99 | ms | 16,928 → 20,622 | 1.218× [1.003, 1.240] | 16,826 → 15,962 | 0.938× [0.897, 0.949] | 16,774 |
| INSERT batch · minimo dei campioni | ms | 10,808 → 9,913 | 1.005× [0.907, 1.099] | 10,840 → 9,931 | 0.916× [0.911, 0.991] | 9,908 |
| INSERT batch · massimo dei campioni | ms | 18,593 → 20,856 | 1.064× [1.054, 1.122] | 18,958 → 15,964 | 0.837× [0.787, 0.842] | 20,718 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 12,422 → 12,627 | 0.999× [0.958, 1.017] | 11,815 → 11,751 | 0.995× [0.985, 0.995] | 10,969 |
| INSERT batch, commit e checkpoint · P95 | ms | 14,429 → 14,242 | 0.994× [0.981, 1.033] | 13,827 → 13,752 | 0.980× [0.963, 0.997] | 12,754 |
| INSERT batch, commit e checkpoint · P99 | ms | 15,399 → 18,525 | 1.166× [1.006, 1.265] | 14,441 → 14,157 | 0.937× [0.901, 0.980] | 16,718 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 9,508 → 8,500 | 1.006× [0.881, 1.075] | 9,584 → 8,669 | 0.916× [0.896, 0.944] | 9,838 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 16,463 → 19,329 | 1.139× [1.063, 1.174] | 17,854 → 14,158 | 0.793× [0.766, 0.813] | 20,631 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | ms | 1,310 → 1,303 | 0.997× [0.995, 1.016] | 1,280 → 1,325 | 1.034× [1.019, 1.039] | 0,060 |
| INSERT batch, esecuzione · P95 | ms | 2,389 → 2,360 | 0.996× [0.954, 1.015] | 2,316 → 2,351 | 1.015× [0.917, 1.022] | 0,081 |
| INSERT batch, esecuzione · P99 | ms | 2,456 → 2,461 | 0.991× [0.974, 1.040] | 2,384 → 2,426 | 1.025× [0.975, 1.040] | 0,087 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 799,500 → 798,625 | 0.989× [0.977, 1.057] | 787,792 → 812,375 | 1.034× [0.902, 1.186] | 22,875 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,582 → 2,523 | 0.974× [0.957, 0.977] | 2,436 → 2,437 | 1.038× [0.986, 1.044] | 0,094 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 14,075 → 13,774 | 0.979× [0.946, 0.997] | 13,726 → 13,659 | 0.999× [0.977, 1.001] | 11,922 |
| UPDATE batch · P95 | ms | 16,736 → 16,317 | 0.981× [0.946, 0.990] | 16,248 → 16,294 | 0.978× [0.965, 1.017] | 12,840 |
| UPDATE batch · P99 | ms | 19,658 → 17,308 | 0.938× [0.851, 0.940] | 17,251 → 19,616 | 1.188× [0.995, 1.189] | 15,987 |
| UPDATE batch · minimo dei campioni | ms | 9,895 → 10,522 | 1.004× [0.989, 1.097] | 10,523 → 10,684 | 1.015× [0.999, 1.098] | 10,862 |
| UPDATE batch · massimo dei campioni | ms | 22,493 → 17,334 | 0.816× [0.765, 1.004] | 20,560 → 23,247 | 1.124× [0.844, 1.435] | 18,927 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,247 → 12,245 | 0.990× [0.982, 1.001] | 12,186 → 11,834 | 1.001× [0.938, 1.004] | 11,878 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,216 → 13,954 | 0.951× [0.921, 1.002] | 13,917 → 14,255 | 1.015× [0.971, 1.055] | 12,792 |
| UPDATE batch, commit e checkpoint · P99 | ms | 18,143 → 14,412 | 0.882× [0.765, 0.910] | 14,241 → 17,699 | 1.270× [1.000, 1.326] | 15,950 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 8,818 → 8,975 | 0.987× [0.931, 1.120] | 9,006 → 9,074 | 1.008× [0.998, 1.050] | 10,794 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 19,598 → 14,468 | 0.738× [0.719, 1.101] | 18,975 → 20,348 | 1.063× [0.761, 1.591] | 18,885 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,712 → 1,590 | 0.953× [0.922, 0.961] | 1,601 → 1,571 | 1.020× [0.981, 1.022] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 2,992 → 2,942 | 0.983× [0.958, 0.997] | 2,984 → 2,963 | 0.983× [0.976, 1.043] | 0,059 |
| UPDATE batch, esecuzione · P99 | ms | 3,126 → 2,994 | 0.964× [0.905, 0.984] | 3,018 → 3,042 | 0.982× [0.977, 1.061] | 0,067 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 0,999 → 1,024 | 1.019× [0.947, 1.039] | 0,981 → 1,101 | 1.062× [0.790, 1.250] | 0,012 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 3,377 → 3,038 | 0.890× [0.873, 1.036] | 3,042 → 3,109 | 0.980× [0.977, 1.090] | 0,072 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 12,914 → 12,947 | 1.003× [1.000, 1.009] | 12,745 → 12,894 | 1.012× [0.952, 1.035] | 11,000 |
| DELETE singolo · P95 | ms | 14,864 → 15,060 | 1.005× [1.000, 1.014] | 14,798 → 14,736 | 0.994× [0.986, 1.002] | 15,834 |
| DELETE singolo · P99 | ms | 15,694 → 16,902 | 1.003× [0.998, 1.203] | 15,807 → 15,912 | 1.002× [0.940, 1.019] | 17,858 |
| DELETE singolo · minimo dei campioni | ms | 9,920 → 10,775 | 1.021× [1.005, 1.086] | 9,940 → 10,707 | 1.018× [1.000, 1.083] | 9,904 |
| DELETE singolo · massimo dei campioni | ms | 16,957 → 19,049 | 1.018× [0.967, 1.218] | 15,883 → 20,148 | 1.282× [0.841, 1.427] | 20,934 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 11,453 → 11,553 | 1.008× [0.985, 1.009] | 10,793 → 11,036 | 1.023× [0.990, 1.054] | 10,988 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,682 → 13,299 | 1.033× [1.002, 1.058] | 12,641 → 12,603 | 0.974× [0.971, 0.997] | 15,815 |
| DELETE singolo, commit e checkpoint · P99 | ms | 13,333 → 15,271 | 1.061× [1.007, 1.332] | 13,362 → 13,674 | 1.049× [1.008, 1.098] | 17,836 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,723 → 9,360 | 1.020× [0.995, 1.162] | 8,537 → 8,173 | 0.988× [0.939, 1.031] | 9,883 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 14,692 → 17,625 | 1.004× [0.954, 1.222] | 13,390 → 18,799 | 1.404× [0.826, 1.491] | 20,916 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | ms | 1,482 → 1,405 | 0.965× [0.910, 1.078] | 1,460 → 1,399 | 1.013× [0.933, 1.104] | 0,011 |
| DELETE singolo, esecuzione · P95 | ms | 2,632 → 2,589 | 0.993× [0.935, 1.016] | 2,595 → 2,634 | 1.029× [0.973, 1.040] | 0,018 |
| DELETE singolo, esecuzione · P99 | ms | 2,712 → 2,642 | 0.994× [0.908, 1.002] | 2,733 → 2,720 | 0.991× [0.955, 1.042] | 0,020 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 892,334 → 899,583 | 1.004× [0.988, 1.009] | 876,250 → 884,500 | 1.012× [0.732, 1.344] | 4 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 2,825 → 2,655 | 0.954× [0.922, 0.961] | 2,743 → 2,731 | 0.989× [0.959, 1.018] | 0,021 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 12,914 → 12,781 | 0.990× [0.987, 1.050] | 12,939 → 12,920 | 1.004× [0.992, 1.030] | 11,020 |
| INSERT singolo · P95 | ms | 14,757 → 14,845 | 1.000× [0.992, 1.051] | 14,734 → 14,751 | 1.001× [0.991, 1.011] | 13,036 |
| INSERT singolo · P99 | ms | 15,600 → 15,681 | 1.001× [0.940, 1.215] | 15,577 → 15,643 | 1.004× [0.955, 1.050] | 16,952 |
| INSERT singolo · minimo dei campioni | ms | 9,894 → 10,799 | 1.091× [0.907, 1.112] | 10,571 → 10,774 | 0.987× [0.927, 1.231] | 10,829 |
| INSERT singolo · massimo dei campioni | ms | 16,528 → 19,033 | 1.152× [0.844, 1.317] | 15,689 → 15,707 | 1.010× [0.961, 1.274] | 17,886 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,566 → 11,096 | 0.967× [0.959, 1.038] | 11,533 → 11,399 | 1.003× [0.988, 1.046] | 11,003 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,724 → 12,894 | 1.013× [0.994, 1.014] | 12,954 → 12,986 | 0.990× [0.967, 1.041] | 13,015 |
| INSERT singolo, commit e checkpoint · P99 | ms | 13,699 → 13,447 | 1.012× [0.880, 1.292] | 13,483 → 13,411 | 0.995× [0.969, 1.058] | 16,927 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,123 → 9,280 | 1.042× [0.906, 1.094] | 8,304 → 9,222 | 1.048× [0.937, 1.202] | 10,803 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 14,465 → 17,750 | 1.227× [0.794, 1.375] | 13,724 → 13,645 | 0.994× [0.959, 1.402] | 17,853 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | ms | 1,396 → 1,249 | 0.892× [0.881, 1.011] | 1,292 → 1,280 | 1.039× [0.950, 1.473] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 2,368 → 2,330 | 0.981× [0.951, 0.989] | 2,306 → 2,383 | 1.035× [1.002, 1.054] | 0,024 |
| INSERT singolo, esecuzione · P99 | ms | 2,484 → 2,360 | 0.976× [0.908, 0.990] | 2,382 → 2,426 | 1.019× [1.003, 1.027] | 0,027 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 752,292 → 755,709 | 1.033× [1.005, 1.046] | 742,083 → 769,583 | 1.037× [0.751, 1.357] | 5,458 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,613 → 2,382 | 0.971× [0.911, 1.023] | 2,390 → 2,434 | 1.004× [0.970, 1.018] | 0,029 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 12,745 → 13,302 | 1.044× [0.988, 1.049] | 12,688 → 12,735 | 1.004× [1.003, 1.004] | 11,140 |
| UPDATE singolo · P95 | ms | 14,469 → 15,024 | 1.013× [0.951, 1.051] | 14,430 → 14,473 | 1.002× [1.001, 1.003] | 14,986 |
| UPDATE singolo · P99 | ms | 17,307 → 15,329 | 0.886× [0.844, 0.999] | 15,259 → 16,672 | 1.004× [0.910, 1.327] | 16,844 |
| UPDATE singolo · minimo dei campioni | ms | 10,607 → 10,775 | 1.016× [0.997, 1.185] | 10,698 → 10,718 | 1.092× [1.001, 1.204] | 10,856 |
| UPDATE singolo · massimo dei campioni | ms | 19,633 → 15,340 | 0.986× [0.781, 0.989] | 16,302 → 17,680 | 1.019× [0.855, 1.212] | 19,899 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,372 → 11,543 | 1.023× [0.946, 1.033] | 11,292 → 11,216 | 0.993× [0.989, 1.002] | 11,117 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,554 → 12,730 | 1.014× [0.888, 1.020] | 12,749 → 12,719 | 1.001× [0.998, 1.008] | 14,948 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 14,855 → 13,192 | 0.888× [0.765, 1.001] | 13,130 → 15,224 | 1.011× [0.966, 1.387] | 16,813 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,146 → 9,682 | 1.043× [0.997, 1.184] | 9,429 → 9,411 | 1.072× [0.997, 1.231] | 10,838 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 18,121 → 14,255 | 0.979× [0.787, 0.990] | 13,712 → 15,548 | 1.009× [0.801, 1.343] | 19,866 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | ms | 1,438 → 1,397 | 0.994× [0.919, 1.009] | 1,386 → 1,475 | 1.063× [1.040, 1.136] | 0,017 |
| UPDATE singolo, esecuzione · P95 | ms | 2,518 → 2,550 | 1.007× [1.000, 1.023] | 2,535 → 2,542 | 1.005× [0.976, 1.012] | 0,029 |
| UPDATE singolo, esecuzione · P99 | ms | 2,618 → 2,645 | 1.026× [0.967, 1.027] | 2,597 → 2,560 | 0.988× [0.983, 0.996] | 0,036 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 157,250 → 137,375 | 0.876× [0.874, 1.065] | 204,458 → 189,542 | 0.720× [0.674, 1.114] | 6,667 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,762 → 2,712 | 0.975× [0.974, 1.030] | 2,717 → 2,621 | 0.974× [0.965, 0.991] | 0,037 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 96,438 → 96,109 | 0.997× [0.991, 0.999] | 96,703 → 96,703 | 1.000× [1.000, 1.002] | 0,020 |
| File principale | MiB | 89,375 → 89,375 | 1.000× [1.000, 1.000] | 89,875 → 89,875 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,568 → 1,746 | 0.680× [0.680, 0.680] | 2,559 → 1,741 | 0.680× [0.680, 0.680] | 600,800 |
| Potenza media attribuita | W | 0,0597 → 0,0569 | 0.961× [0.907, 0.991] | 0,0602 → 0,0559 | 0.978× [0.831, 1.051] | 0,0048 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.951 → 8.958 | 0.997× [0.990, 1.003] | 8.951 → 8.951 | 1.002× [1.000, 1.003] | 7.703 |
| CPU di sistema | s | 1,261 → 1,216 | 0.969× [0.924, 1.026] | 1,221 → 1,203 | 1.018× [0.986, 1.071] | 0,345 |
| CPU totale | s | 2,064 → 2,004 | 0.971× [0.946, 1.023] | 2,033 → 1,991 | 1.007× [0.979, 1.060] | 0,397 |
| CPU utente | ms | 801,379 → 787,814 | 0.983× [0.973, 1.019] | 806,740 → 787,402 | 0.989× [0.969, 1.045] | 52,066 |
| Occupazione CPU del processo | % | 24,89 → 24,12 | 0.979× [0.945, 1.041] | 24,99 → 24,91 | 1.000× [0.997, 1.046] | 5,59 |
| RSS corrente a fine telemetria | MiB | 9,500 → 9,578 | 1.007× [1.002, 1.010] | 9,953 → 10,016 | 1.008× [0.981, 1.017] | 7,125 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 4 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 503,534 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 229,516 → 156,090 | 0.680× [0.680, 0.680] | 229,992 → 156,469 | 0.680× [0.680, 0.680] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 27,439 → 18,786 | 0.686× [0.679, 0.692] | 28,274 → 19,132 | 0.676× [0.671, 0.693] | 1,652 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 494,978 → 467,880 | 0.945× [0.908, 0.983] | 485,778 → 446,830 | 0.984× [0.842, 1.032] | 33,641 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 123 → 130 | 1.057× [0.984, 1.092] | 129 → 125 | 0.969× [0.946, 1.076] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,500 → 9,578 | 1.007× [1.002, 1.010] | 9,953 → 10,016 | 1.008× [0.981, 1.017] | 7,125 |
| Intervallo wall della telemetria | s | 8,364 → 8,309 | 0.991× [0.983, 1.001] | 8,135 → 8,178 | 1.006× [0.982, 1.013] | 7,104 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 65,10 → 63,39 | 0.984× [0.957, 0.999] | 63,86 → 64,01 | 0.992× [0.979, 1.018] | 88,40 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 147,60 → 144,05 | 1.005× [0.973, 1.010] | 147,80 → 147,22 | 1.002× [0.984, 1.010] | 52.151,51 |
| DELETE batch · frequenza di servizio | op/s | 44,85 → 44,42 | 0.990× [0.962, 1.003] | 44,59 → 44,61 | 0.995× [0.989, 1.008] | 88,23 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 64,70 → 63,67 | 0.980× [0.967, 0.993] | 65,98 → 62,85 | 0.952× [0.948, 0.984] | 85,38 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 246,11 → 246,83 | 1.003× [1.001, 1.003] | 248,53 → 249,89 | 1.005× [0.997, 1.007] | 18.144,70 |
| INSERT batch · frequenza di servizio | op/s | 51,23 → 50,57 | 0.985× [0.974, 0.995] | 52,14 → 50,20 | 0.963× [0.958, 0.989] | 84,94 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 64,93 → 63,95 | 0.986× [0.946, 1.013] | 64,54 → 63,84 | 0.999× [0.989, 1.003] | 87,33 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 147,47 → 144,99 | 1.006× [0.976, 1.008] | 148,32 → 147,58 | 0.999× [0.991, 1.002] | 28.378,90 |
| UPDATE batch · frequenza di servizio | op/s | 44,73 → 44,42 | 0.993× [0.955, 1.011] | 44,91 → 44,56 | 0.996× [0.992, 1.003] | 87,06 |
| Consolidamento | ms | 0 → 0 | — | 19,162 → 19,216 | 1.047× [0.958, 1.051] | 0 |
| Commit in preparazione | ms | 16,881 → 15,331 | 0.999× [0.863, 1.150] | 16,357 → 16,315 | 0.952× [0.939, 1.143] | 8,272 |
| Caricamento in preparazione | ms | 3,454 → 2,937 | 0.833× [0.750, 0.991] | 2,918 → 2,936 | 1.006× [0.992, 1.016] | 4,782 |
| Preparazione | ms | 39,918 → 39,081 | 0.974× [0.949, 0.979] | 58,579 → 59,744 | 1.016× [0.975, 1.060] | 22,119 |
| Apertura e schema in preparazione | ms | 21,475 → 20,813 | 0.947× [0.881, 1.097] | 20,694 → 21,155 | 1.022× [1.014, 1.039] | 9,066 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 87,21 → 87,53 | 1.003× [0.976, 1.040] | 85,34 → 86,05 | 1.001× [0.970, 1.019] | 85,40 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 193,19 → 192,12 | 0.995× [0.982, 0.996] | 195,07 → 194,41 | 0.996× [0.994, 0.998] | 86.941,40 |
| DELETE singolo · frequenza di servizio | op/s | 60,07 → 59,89 | 0.996× [0.982, 1.027] | 59,37 → 59,65 | 1.000× [0.978, 1.012] | 85,29 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 83,37 → 87,20 | 1.011× [1.006, 1.046] | 84,15 → 83,47 | 0.992× [0.980, 1.015] | 88,00 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 252,99 → 255,97 | 1.012× [1.004, 1.027] | 254,47 → 253,80 | 0.997× [0.997, 1.006] | 75.340,92 |
| INSERT singolo · frequenza di servizio | op/s | 62,71 → 65,04 | 1.015× [1.006, 1.037] | 63,22 → 62,79 | 0.993× [0.984, 1.012] | 87,88 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 85,58 → 83,60 | 0.977× [0.975, 1.069] | 82,75 → 85,59 | 1.015× [1.003, 1.052] | 85,69 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 210,55 → 207,00 | 0.996× [0.978, 1.006] | 210,07 → 208,49 | 0.995× [0.993, 1.006] | 45.592,57 |
| UPDATE singolo · frequenza di servizio | op/s | 60,47 → 59,50 | 0.984× [0.977, 1.048] | 59,37 → 60,63 | 1.012× [1.001, 1.034] | 85,52 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 22,283 → 22,679 | 1.018× [1.002, 1.043] | 22,315 → 22,283 | 1.001× [0.999, 1.022] | 11,034 |
| DELETE batch · P95 | ms | 23,312 → 23,297 | 0.999× [0.997, 1.007] | 23,321 → 23,424 | 1.007× [0.968, 1.008] | 12,035 |
| DELETE batch · minimo dei campioni | ms | 20,375 → 21,268 | 1.039× [1.002, 1.148] | 21,269 → 21,296 | 1.001× [0.864, 1.003] | 10,028 |
| DELETE batch · massimo dei campioni | ms | 24,184 → 24,200 | 0.965× [0.861, 1.040] | 23,361 → 24,274 | 1.043× [1.034, 1.045] | 12,936 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 15,425 → 15,926 | 1.026× [1.006, 1.053] | 15,505 → 15,505 | 1.005× [0.997, 1.031] | 11,010 |
| DELETE batch, commit e checkpoint · P95 | ms | 16,515 → 16,522 | 1.000× [1.000, 1.004] | 16,641 → 16,635 | 1.004× [0.953, 1.016] | 12,012 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 13,656 → 14,387 | 1.054× [1.013, 1.205] | 14,480 → 14,397 | 0.995× [0.797, 1.003] | 10,006 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 16,979 → 17,212 | 0.970× [0.808, 1.059] | 16,647 → 17,476 | 1.058× [1.043, 1.069] | 12,920 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | ms | 6,772 → 6,944 | 0.992× [0.989, 1.025] | 6,749 → 6,796 | 1.005× [0.990, 1.018] | 0,021 |
| DELETE batch, esecuzione · P95 | ms | 6,857 → 7,059 | 1.001× [0.985, 1.036] | 6,936 → 6,918 | 0.997× [0.990, 1.010] | 0,025 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 6,687 → 6,780 | 0.993× [0.988, 1.026] | 6,654 → 6,630 | 0.997× [0.985, 1.009] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 6,867 → 7,084 | 1.014× [0.985, 1.038] | 6,945 → 6,923 | 0.988× [0.988, 1.018] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 19,873 → 19,914 | 1.002× [1.002, 1.003] | 19,055 → 19,893 | 1.047× [1.043, 1.048] | 11,901 |
| INSERT batch · P95 | ms | 20,068 → 21,068 | 1.023× [1.008, 1.088] | 20,847 → 21,796 | 1.046× [0.997, 1.092] | 11,982 |
| INSERT batch · minimo dei campioni | ms | 17,922 → 18,044 | 1.007× [1.002, 1.065] | 17,940 → 17,954 | 0.997× [0.994, 1.055] | 10,997 |
| INSERT batch · massimo dei campioni | ms | 20,930 → 21,829 | 1.043× [1.003, 1.056] | 20,989 → 21,954 | 1.046× [0.956, 1.339] | 12,043 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 15,694 → 15,877 | 1.007× [1.003, 1.012] | 15,045 → 15,839 | 1.051× [1.050, 1.064] | 11,842 |
| INSERT batch, commit e checkpoint · P95 | ms | 16,022 → 16,983 | 1.030× [1.009, 1.110] | 16,845 → 17,815 | 1.058× [0.998, 1.114] | 11,959 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 13,826 → 14,012 | 1.013× [1.004, 1.090] | 13,898 → 13,919 | 0.995× [0.990, 1.070] | 10,935 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 16,852 → 17,572 | 1.043× [1.007, 1.074] | 16,961 → 17,973 | 1.060× [0.956, 1.417] | 11,973 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | ms | 4,060 → 4,039 | 0.996× [0.991, 0.997] | 4,033 → 4,002 | 0.992× [0.991, 1.003] | 0,059 |
| INSERT batch, esecuzione · P95 | ms | 4,121 → 4,174 | 1.012× [0.990, 1.013] | 4,104 → 4,113 | 1.002× [0.997, 1.015] | 0,072 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 3,975 → 3,968 | 0.995× [0.987, 1.011] | 3,898 → 3,891 | 0.996× [0.980, 0.998] | 0,023 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,226 → 4,278 | 1.012× [0.990, 1.039] | 4,136 → 4,135 | 1.000× [0.996, 1.023] | 0,081 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 22,207 → 22,590 | 1.017× [0.978, 1.039] | 22,264 → 22,522 | 1.012× [0.977, 1.013] | 11,057 |
| UPDATE batch · P95 | ms | 23,267 → 23,596 | 1.018× [0.975, 1.048] | 24,148 → 23,610 | 0.979× [0.977, 1.016] | 12,028 |
| UPDATE batch · minimo dei campioni | ms | 20,376 → 20,994 | 1.019× [1.007, 1.091] | 20,115 → 21,405 | 1.057× [1.020, 1.113] | 9,971 |
| UPDATE batch · massimo dei campioni | ms | 23,306 → 23,640 | 1.019× [0.974, 1.051] | 24,178 → 23,895 | 1.017× [0.981, 1.026] | 13,019 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 15,485 → 15,746 | 1.033× [0.969, 1.045] | 15,506 → 15,705 | 1.013× [0.970, 1.013] | 11,021 |
| UPDATE batch, commit e checkpoint · P95 | ms | 16,512 → 16,788 | 1.023× [0.976, 1.064] | 17,308 → 16,875 | 0.971× [0.967, 1.023] | 11,991 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 13,621 → 14,072 | 1.029× [1.011, 1.122] | 13,528 → 14,626 | 1.081× [1.013, 1.174] | 9,931 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 16,526 → 16,791 | 1.017× [0.976, 1.074] | 17,400 → 16,922 | 1.021× [0.967, 1.028] | 13,002 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 6,787 → 6,852 | 0.993× [0.982, 1.028] | 6,727 → 6,783 | 1.005× [1.001, 1.013] | 0,034 |
| UPDATE batch, esecuzione · P95 | ms | 6,879 → 7,002 | 1.009× [0.996, 1.018] | 6,907 → 6,901 | 0.999× [0.998, 1.003] | 0,045 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,637 → 6,730 | 1.005× [0.992, 1.028] | 6,584 → 6,618 | 1.001× [1.000, 1.012] | 0,014 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 7,068 → 7,162 | 0.995× [0.994, 1.038] | 6,948 → 6,973 | 1.003× [1.003, 1.014] | 0,067 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 16,804 → 16,939 | 1.008× [0.995, 1.011] | 16,896 → 16,800 | 1.002× [0.993, 1.006] | 11,890 |
| DELETE singolo · P95 | ms | 17,927 → 17,956 | 1.007× [1.000, 1.007] | 17,887 → 17,909 | 1.004× [0.854, 1.049] | 12,011 |
| DELETE singolo · minimo dei campioni | ms | 15,802 → 14,045 | 0.936× [0.876, 0.952] | 13,896 → 15,016 | 1.140× [0.992, 1.160] | 10,010 |
| DELETE singolo · massimo dei campioni | ms | 18,844 → 18,046 | 0.960× [0.952, 1.007] | 21,874 → 21,808 | 1.008× [0.914, 1.106] | 14,088 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 11,662 → 11,708 | 1.000× [0.984, 1.013] | 11,782 → 11,670 | 1.001× [0.991, 1.018] | 11,876 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,614 → 12,861 | 1.003× [0.998, 1.037] | 12,768 → 12,797 | 1.011× [0.821, 1.067] | 12,006 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 10,691 → 8,976 | 0.903× [0.799, 0.918] | 8,876 → 9,927 | 1.206× [0.994, 1.266] | 9,998 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,780 → 12,887 | 1.006× [0.973, 1.008] | 16,509 → 16,390 | 1.005× [0.872, 1.138] | 14,077 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | ms | 5,117 → 5,184 | 1.013× [1.005, 1.015] | 5,105 → 5,139 | 1.009× [1.005, 1.010] | 0,011 |
| DELETE singolo, esecuzione · P95 | ms | 5,205 → 5,268 | 1.012× [1.001, 1.028] | 5,227 → 5,272 | 1.009× [0.971, 1.022] | 0,016 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 4,989 → 5,058 | 1.011× [0.994, 1.014] | 4,975 → 5,000 | 1.005× [0.980, 1.015] | 0,005 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 5,452 → 5,408 | 0.954× [0.909, 1.023] | 5,364 → 5,459 | 1.018× [1.004, 1.024] | 0,019 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 15,391 → 15,375 | 0.999× [0.967, 1.021] | 15,362 → 15,418 | 1.003× [0.959, 1.007] | 11,058 |
| INSERT singolo · P95 | ms | 17,300 → 16,403 | 0.953× [0.944, 1.002] | 17,365 → 17,402 | 1.004× [0.817, 1.106] | 12,079 |
| INSERT singolo · minimo dei campioni | ms | 13,475 → 14,259 | 0.998× [0.995, 1.064] | 14,275 → 14,193 | 0.994× [0.931, 1.006] | 10,958 |
| INSERT singolo · massimo dei campioni | ms | 18,385 → 17,211 | 0.986× [0.727, 1.001] | 21,395 → 21,328 | 1.002× [0.907, 1.040] | 14,010 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,484 → 11,481 | 1.000× [0.958, 1.028] | 11,453 → 11,506 | 1.005× [0.947, 1.008] | 11,043 |
| INSERT singolo, commit e checkpoint · P95 | ms | 13,379 → 12,472 | 0.947× [0.924, 1.000] | 13,448 → 13,497 | 1.004× [0.790, 1.138] | 12,064 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,610 → 10,392 | 0.999× [0.995, 1.085] | 10,343 → 10,285 | 1.000× [0.913, 1.005] | 10,939 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 13,525 → 13,274 | 0.981× [0.671, 1.072] | 17,497 → 17,120 | 1.012× [0.887, 1.032] | 13,990 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | ms | 3,922 → 3,893 | 0.993× [0.991, 0.996] | 3,898 → 3,891 | 0.995× [0.995, 1.004] | 0,014 |
| INSERT singolo, esecuzione · P95 | ms | 3,988 → 3,998 | 1.002× [0.995, 1.016] | 4,052 → 4,067 | 1.001× [0.995, 1.048] | 0,017 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 3,849 → 3,841 | 0.998× [0.990, 1.003] | 3,833 → 3,807 | 1.003× [0.984, 1.004] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 4,609 → 4,169 | 0.871× [0.720, 0.958] | 4,276 → 4,208 | 0.997× [0.965, 1.055] | 0,018 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 17,143 → 16,701 | 0.974× [0.966, 1.023] | 17,151 → 16,622 | 0.965× [0.964, 0.973] | 11,908 |
| UPDATE singolo · P95 | ms | 18,140 → 18,337 | 1.015× [0.867, 1.056] | 18,171 → 18,445 | 1.058× [1.015, 1.064] | 11,993 |
| UPDATE singolo · minimo dei campioni | ms | 10,621 → 10,722 | 1.099× [0.918, 1.190] | 10,697 → 9,592 | 0.897× [0.682, 1.215] | 10,921 |
| UPDATE singolo · massimo dei campioni | ms | 18,214 → 18,478 | 1.013× [0.731, 1.066] | 18,179 → 18,871 | 1.038× [1.024, 1.183] | 12,020 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 12,050 → 11,944 | 0.991× [0.950, 1.031] | 12,161 → 11,573 | 0.953× [0.945, 0.960] | 11,885 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 13,145 → 13,166 | 1.016× [0.831, 1.066] | 13,096 → 13,294 | 1.076× [1.015, 1.085] | 11,982 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,548 → 10,417 | 1.084× [1.011, 1.283] | 10,542 → 9,345 | 0.886× [0.762, 1.132] | 10,870 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 13,196 → 13,441 | 1.019× [0.661, 1.085] | 13,217 → 13,970 | 1.057× [1.041, 1.255] | 12,003 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | ms | 4,987 → 5,063 | 1.008× [0.990, 1.021] | 4,982 → 5,047 | 1.008× [0.995, 1.013] | 0,020 |
| UPDATE singolo, esecuzione · P95 | ms | 5,065 → 5,193 | 1.000× [0.998, 1.029] | 5,097 → 5,131 | 1.004× [0.995, 1.007] | 0,046 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 133,792 → 108,875 | 0.810× [0.677, 0.976] | 155,084 → 151,291 | 0.958× [0.951, 0.976] | 7,166 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,194 → 5,198 | 0.986× [0.975, 1.008] | 5,123 → 5,151 | 1.005× [0.992, 1.007] | 0,047 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 59,453 → 60,359 | 1.000× [1.000, 1.015] | 63,375 → 62,516 | 0.986× [0.986, 1.014] | 0,133 |
| File principale | MiB | 59,422 → 59,422 | 1.000× [1.000, 1.000] | 62,438 → 62,438 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,040 → 2,922 | 0.961× [0.961, 0.961] | 2,952 → 2,843 | 0.963× [0.961, 0.963] | 26,088 |
| Potenza media attribuita | W | 0,5452 → 0,5453 | 0.994× [0.980, 1.007] | 0,5489 → 0,5478 | 1.005× [0.982, 1.006] | 0,0077 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2.033 → 2.047 | 1.010× [1.004, 1.020] | 2.030 → 2.048 | 1.005× [0.992, 1.031] | 1.536 |
| CPU di sistema | ms | 253,826 → 253,554 | 1.001× [0.999, 1.009] | 251,818 → 254,059 | 1.000× [0.996, 1.018] | 64,491 |
| CPU totale | ms | 978,010 → 967,295 | 0.985× [0.981, 0.994] | 978,499 → 968,538 | 0.987× [0.987, 0.990] | 77,203 |
| CPU utente | ms | 721,245 → 713,741 | 0.977× [0.974, 0.992] | 726,681 → 715,410 | 0.984× [0.977, 0.986] | 12,712 |
| Occupazione CPU del processo | % | 41,42 → 40,73 | 0.984× [0.980, 1.000] | 41,39 → 41,05 | 0.994× [0.977, 0.996] | 5,53 |
| RSS corrente a fine telemetria | MiB | 11,344 → 11,391 | 0.996× [0.946, 1.011] | 13,312 → 13,359 | 1.004× [1.000, 1.005] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 180,660 → 173,621 | 0.961× [0.961, 0.961] | 184,324 → 177,535 | 0.963× [0.961, 0.963] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 76,250 → 73,519 | 0.964× [0.947, 0.976] | 77,962 → 75,168 | 0.967× [0.953, 0.969] | 2,482 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,287 → 1,281 | 0.992× [0.991, 0.995] | 1,298 → 1,294 | 0.999× [0.993, 0.999] | 0,011 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 155 → 156 | 0.994× [0.802, 1.020] | 219 → 218 | 0.995× [0.982, 1.000] | 123 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,344 → 11,391 | 0.996× [0.946, 1.011] | 13,312 → 13,359 | 1.004× [1.000, 1.005] | 8,672 |
| Intervallo wall della telemetria | s | 2,369 → 2,362 | 0.997× [0.985, 1.015] | 2,364 → 2,362 | 0.994× [0.993, 1.011] | 1,396 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 19,56 → 19,83 | 1.012× [0.968, 1.037] | 19,14 → 19,77 | 1.009× [0.987, 1.284] | 86,30 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 16,25 → 16,09 | 0.988× [0.974, 1.000] | 16,23 → 16,35 | 1.012× [1.007, 1.019] | 95.617,53 |
| DELETE batch · frequenza di servizio | op/s | 8,89 → 8,93 | 0.991× [0.986, 1.010] | 8,78 → 9,05 | 1.008× [1.004, 1.132] | 86,22 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 20,28 → 20,83 | 1.009× [0.983, 1.027] | 19,83 → 19,64 | 1.032× [0.968, 1.103] | 83,81 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 29,59 → 29,70 | 0.997× [0.994, 1.029] | 29,34 → 29,75 | 1.018× [1.014, 1.021] | 32.042,38 |
| INSERT batch · frequenza di servizio | op/s | 12,02 → 12,31 | 1.004× [0.987, 1.028] | 11,90 → 11,83 | 1.026× [0.986, 1.071] | 83,53 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 19,99 → 20,55 | 1.009× [0.979, 1.043] | 18,97 → 19,24 | 1.014× [1.014, 1.062] | 88,74 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 16,38 → 16,39 | 1.009× [0.980, 1.013] | 16,08 → 16,38 | 1.019× [1.018, 1.021] | 27.324,64 |
| UPDATE batch · frequenza di servizio | op/s | 9,01 → 9,08 | 1.007× [0.996, 1.011] | 8,70 → 8,85 | 1.018× [1.016, 1.040] | 88,57 |
| Consolidamento | ms | 0 → 0 | — | 85,041 → 85,849 | 1.009× [0.998, 1.129] | 0 |
| Commit in preparazione | ms | 51,941 → 47,937 | 0.939× [0.923, 0.979] | 50,630 → 51,187 | 1.004× [0.939, 1.248] | 13,176 |
| Caricamento in preparazione | ms | 21,012 → 20,333 | 0.967× [0.917, 0.997] | 20,428 → 20,703 | 1.013× [0.999, 1.091] | 49,180 |
| Preparazione | ms | 94,218 → 88,670 | 0.947× [0.941, 1.000] | 174,961 → 176,729 | 0.999× [0.998, 1.207] | 72,021 |
| Apertura e schema in preparazione | ms | 20,848 → 20,399 | 1.014× [0.945, 1.053] | 18,553 → 21,682 | 1.117× [0.982, 1.585] | 9,696 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 78,21 → 77,13 | 0.942× [0.903, 1.050] | 36,99 → 35,12 | 0.917× [0.855, 1.014] | 85,65 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 22,53 → 22,81 | 1.004× [0.989, 1.016] | 22,21 → 22,16 | 0.999× [0.998, 1.000] | 103.745,20 |
| DELETE singolo · frequenza di servizio | op/s | 17,36 → 17,61 | 0.991× [0.978, 1.014] | 13,96 → 13,51 | 0.968× [0.937, 1.005] | 85,58 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 73,31 → 79,57 | 1.072× [1.015, 1.085] | 33,39 → 31,51 | 0.944× [0.862, 1.022] | 85,69 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 29,53 → 30,17 | 1.017× [0.999, 1.022] | 29,22 → 29,26 | 1.005× [1.001, 1.030] | 158.236,19 |
| INSERT singolo · frequenza di servizio | op/s | 21,12 → 21,87 | 1.020× [1.020, 1.036] | 15,49 → 15,15 | 0.988× [0.931, 1.013] | 85,64 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 76,67 → 85,60 | 1.116× [1.112, 1.167] | 71,39 → 73,97 | 1.049× [0.915, 1.129] | 86,69 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 33,83 → 33,94 | 0.981× [0.965, 1.010] | 33,91 → 34,13 | 1.007× [0.998, 1.028] | 94.120,60 |
| UPDATE singolo · frequenza di servizio | op/s | 23,84 → 24,30 | 1.028× [1.020, 1.037] | 22,43 → 23,36 | 1.013× [0.989, 1.045] | 86,60 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 112,557 → 112,530 | 0.999× [0.999, 1.009] | 113,453 → 110,405 | 0.999× [0.857, 1.002] | 11,869 |
| DELETE batch · minimo dei campioni | ms | 111,483 → 110,618 | 1.014× [0.980, 1.033] | 112,283 → 109,627 | 0.993× [0.929, 0.998] | 10,974 |
| DELETE batch · massimo dei campioni | ms | 113,450 → 113,885 | 1.005× [0.993, 1.011] | 115,776 → 113,649 | 0.982× [0.869, 0.990] | 11,988 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 51,255 → 50,187 | 0.994× [0.971, 1.005] | 52,898 → 50,296 | 0.987× [0.751, 1.012] | 11,860 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 50,341 → 49,268 | 0.993× [0.917, 1.063] | 50,530 → 50,167 | 0.998× [0.885, 1.020] | 10,963 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 51,443 → 51,822 | 1.005× [0.978, 1.033] | 53,279 → 51,286 | 0.988× [0.727, 1.007] | 11,978 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | ms | 61,467 → 62,765 | 1.025× [1.007, 1.032] | 61,751 → 60,238 | 0.989× [0.965, 0.991] | 0,009 |
| DELETE batch, esecuzione · minimo dei campioni | ms | 60,805 → 60,853 | 1.001× [0.996, 1.022] | 60,649 → 59,331 | 0.978× [0.972, 1.014] | 0,008 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 62,194 → 62,854 | 1.011× [0.996, 1.028] | 62,877 → 61,423 | 0.977× [0.975, 1.027] | 0,013 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 82,925 → 82,930 | 1.023× [0.998, 1.026] | 83,920 → 83,962 | 0.979× [0.861, 1.011] | 11,963 |
| INSERT batch · minimo dei campioni | ms | 81,893 → 77,752 | 0.999× [0.942, 1.013] | 82,932 → 80,901 | 0.974× [0.968, 1.012] | 11,946 |
| INSERT batch · massimo dei campioni | ms | 85,928 → 83,076 | 0.979× [0.967, 1.001] | 84,639 → 85,612 | 0.975× [0.972, 1.019] | 12,010 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 49,441 → 48,633 | 1.000× [0.984, 1.041] | 50,658 → 50,654 | 0.975× [0.814, 1.034] | 11,920 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 48,077 → 45,303 | 1.018× [0.942, 1.025] | 48,672 → 47,661 | 0.978× [0.960, 1.025] | 11,893 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 52,270 → 50,191 | 0.988× [0.960, 0.993] | 50,973 → 52,238 | 0.972× [0.945, 1.041] | 11,982 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | ms | 33,658 → 33,365 | 0.991× [0.972, 1.020] | 33,957 → 33,060 | 0.972× [0.957, 0.984] | 0,029 |
| INSERT batch, esecuzione · minimo dei campioni | ms | 33,471 → 32,884 | 1.001× [0.951, 1.004] | 33,632 → 32,794 | 0.987× [0.969, 0.995] | 0,024 |
| INSERT batch, esecuzione · massimo dei campioni | ms | 34,327 → 34,226 | 0.995× [0.993, 1.016] | 34,482 → 34,058 | 0.988× [0.978, 1.010] | 0,041 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 110,909 → 111,273 | 1.003× [0.991, 1.014] | 115,732 → 110,050 | 0.974× [0.915, 0.974] | 11,858 |
| UPDATE batch · minimo dei campioni | ms | 108,793 → 107,121 | 0.989× [0.985, 0.990] | 110,776 → 109,511 | 1.001× [0.978, 1.004] | 10,937 |
| UPDATE batch · massimo dei campioni | ms | 112,700 → 111,974 | 0.990× [0.985, 1.009] | 117,283 → 114,578 | 0.977× [0.969, 0.994] | 11,970 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 49,989 → 49,662 | 1.020× [0.993, 1.034] | 52,773 → 50,399 | 0.971× [0.868, 0.988] | 11,817 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 49,094 → 46,983 | 0.979× [0.935, 0.995] | 49,528 → 48,789 | 1.012× [0.963, 1.032] | 10,896 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 51,647 → 50,413 | 0.961× [0.950, 1.051] | 54,894 → 53,580 | 0.976× [0.941, 1.006] | 11,957 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | ms | 60,840 → 61,043 | 1.001× [0.991, 1.020] | 62,228 → 60,721 | 0.978× [0.976, 0.981] | 0,035 |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 60,110 → 60,859 | 0.999× [0.998, 1.019] | 61,198 → 59,651 | 0.976× [0.966, 0.990] | 0,012 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 62,227 → 61,086 | 0.972× [0.972, 1.023] | 62,626 → 61,622 | 0.980× [0.979, 1.003] | 0,057 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 57,920 → 56,767 | 1.002× [0.980, 1.017] | 56,978 → 57,958 | 1.016× [0.877, 1.037] | 11,996 |
| DELETE singolo · minimo dei campioni | ms | 55,945 → 55,889 | 1.009× [0.981, 1.018] | 55,944 → 57,882 | 1.017× [1.003, 1.036] | 11,026 |
| DELETE singolo · massimo dei campioni | ms | 57,941 → 57,869 | 1.017× [0.997, 1.032] | 101,928 → 104,956 | 1.030× [0.971, 1.236] | 12,093 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 13,164 → 13,037 | 1.080× [0.876, 1.138] | 12,394 → 14,431 | 1.100× [0.708, 1.241] | 11,992 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 11,398 → 12,024 | 1.090× [1.005, 1.117] | 12,086 → 13,357 | 1.089× [0.965, 1.160] | 11,009 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 13,232 → 13,433 | 1.094× [0.901, 1.096] | 54,963 → 57,326 | 1.043× [0.940, 1.417] | 12,087 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | ms | 44,161 → 43,901 | 1.005× [0.991, 1.015] | 45,089 → 43,760 | 0.989× [0.954, 0.998] | 0,006 |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 43,548 → 43,157 | 1.000× [0.985, 1.017] | 43,662 → 43,526 | 0.999× [0.992, 1.014] | 0,004 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 45,556 → 44,443 | 0.978× [0.976, 1.012] | 46,445 → 47,629 | 1.014× [1.009, 1.039] | 0,019 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 47,728 → 45,862 | 0.980× [0.961, 0.984] | 49,872 → 46,832 | 0.956× [0.890, 1.050] | 11,975 |
| INSERT singolo · minimo dei campioni | ms | 45,581 → 44,655 | 0.980× [0.979, 0.981] | 45,832 → 45,574 | 0.994× [0.990, 0.994] | 10,994 |
| INSERT singolo · massimo dei campioni | ms | 48,647 → 46,733 | 0.979× [0.956, 0.982] | 95,230 → 98,157 | 1.003× [1.000, 1.215] | 12,001 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 13,228 → 12,736 | 0.963× [0.913, 1.014] | 15,204 → 14,379 | 0.892× [0.803, 1.273] | 11,969 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 12,738 → 12,015 | 0.943× [0.923, 0.954] | 13,301 → 12,812 | 0.993× [0.963, 1.084] | 10,987 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 14,830 → 12,950 | 0.962× [0.866, 0.986] | 59,805 → 61,358 | 1.002× [0.995, 1.312] | 11,993 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | ms | 33,396 → 33,220 | 1.000× [0.995, 1.010] | 34,667 → 32,762 | 0.952× [0.944, 0.994] | 0,006 |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 33,213 → 32,640 | 0.996× [0.966, 0.999] | 32,739 → 32,453 | 0.984× [0.954, 0.998] | 0,005 |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 34,966 → 34,144 | 0.976× [0.948, 1.004] | 35,425 → 36,798 | 1.008× [1.006, 1.053] | 0,008 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 56,687 → 55,657 | 0.977× [0.930, 0.982] | 56,165 → 56,221 | 1.012× [0.995, 1.013] | 11,938 |
| UPDATE singolo · minimo dei campioni | ms | 10,700 → 9,949 | 0.933× [0.806, 1.078] | 11,936 → 12,875 | 1.090× [0.999, 1.143] | 11,009 |
| UPDATE singolo · massimo dei campioni | ms | 58,463 → 56,255 | 0.982× [0.962, 1.023] | 63,482 → 57,544 | 0.977× [0.874, 0.994] | 11,992 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 13,259 → 11,371 | 0.858× [0.722, 0.909] | 13,063 → 13,608 | 1.042× [0.938, 1.053] | 11,930 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,520 → 9,803 | 0.934× [0.805, 1.040] | 11,722 → 12,467 | 1.000× [0.987, 1.092] | 11,000 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 15,348 → 12,738 | 0.944× [0.830, 0.968] | 16,435 → 14,482 | 0.927× [0.721, 1.127] | 11,984 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | ms | 44,244 → 43,614 | 1.009× [0.986, 1.016] | 43,258 → 43,752 | 1.010× [1.000, 1.029] | 0,009 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 168,083 → 144,666 | 0.874× [0.856, 0.881] | 211,250 → 199,084 | 0.942× [0.936, 0.964] | 7,083 |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 44,264 → 44,717 | 1.030× [0.995, 1.056] | 45,755 → 43,935 | 0.960× [0.947, 0.995] | 0,015 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,812 → 80,812 | 1.000× [1.000, 1.000] | 112,797 → 112,781 | 1.000× [0.999, 1.000] | 1,195 |
| File principale | MiB | 77,828 → 77,828 | 1.000× [1.000, 1.000] | 106,156 → 106,156 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,762 → 3,750 | 0.997× [0.997, 0.997] | 3,256 → 3,249 | 0.998× [0.998, 1.000] | 0,399 |
| Potenza media attribuita | W | 1,1183 → 1,1324 | 1.000× [0.997, 1.017] | 1,0931 → 1,0796 | 1.002× [0.988, 1.029] | 0,0385 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 731 → 728 | 0.993× [0.985, 0.996] | 859 → 849 | 0.982× [0.972, 0.988] | 223 |
| CPU di sistema | ms | 219,505 → 201,001 | 0.956× [0.916, 1.003] | 263,913 → 247,243 | 0.943× [0.931, 0.983] | 7,624 |
| CPU totale | s | 1,250 → 1,218 | 0.979× [0.971, 0.991] | 1,341 → 1,301 | 0.971× [0.970, 0.978] | 0,028 |
| CPU utente | s | 1,030 → 1,017 | 0.988× [0.974, 0.993] | 1,082 → 1,057 | 0.978× [0.977, 0.980] | 0,021 |
| Occupazione CPU del processo | % | 82,12 → 82,51 | 1.002× [0.993, 1.005] | 81,94 → 80,41 | 1.002× [0.981, 1.014] | 12,12 |
| RSS corrente a fine telemetria | MiB | 25,609 → 25,578 | 1.000× [0.996, 1.001] | 25,812 → 25,781 | 0.999× [0.993, 1.000] | 23,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 292,797 → 291,883 | 0.997× [0.997, 0.997] | 345,621 → 344,918 | 0.998× [0.998, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 193,297 → 197,732 | 1.019× [1.008, 1.023] | 210,289 → 212,012 | 1.025× [1.008, 1.043] | 2,052 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 1,697 → 1,678 | 0.989× [0.975, 0.991] | 1,797 → 1,758 | 0.978× [0.978, 0.984] | 0,009 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 815 → 810 | 0.998× [0.991, 1.001] | 800 → 797 | 0.994× [0.983, 0.999] | 992 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,609 → 25,578 | 1.000× [0.996, 1.001] | 25,812 → 25,781 | 0.999× [0.993, 1.000] | 23,625 |
| Intervallo wall della telemetria | s | 1,515 → 1,476 | 0.978× [0.975, 0.989] | 1,644 → 1,627 | 0.976× [0.957, 0.990] | 0,232 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,696 |
| Preparazione e interruzione del processo figlio | ms | 39,722 → 40,932 | 1.025× [0.973, 1.120] | 52,746 → 53,178 | 1.008× [0.978, 1.081] | 27,702 |
| Riapertura | µs | 264,875 → 265,667 | 1.018× [0.904, 1.125] | 267,417 → 264,458 | 0.989× [0.987, 0.989] | 575,083 |
| Preparazione | ms | 39,722 → 40,932 | 1.025× [0.973, 1.120] | 52,746 → 53,178 | 1.008× [0.978, 1.081] | 27,702 |
| Verifica dei risultati | µs | 269,500 → 277,709 | 1.049× [0.954, 1.052] | 339,875 → 339,500 | 1.009× [0.965, 1.013] | 184,709 |
| Durata totale del recupero nel processo padre | ms | 0,547 → 0,566 | 1.033× [0.926, 1.094] | 0,621 → 0,623 | 1.003× [0.979, 1.004] | 7,758 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 640 → 640 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,797 → 6,766 | 0.995× [0.993, 0.995] | 7 → 6,969 | 0.996× [0.996, 0.998] | 6,688 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1285 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 305 → 320 | 1.049× [0.900, 1.131] | 332 → 328 | 0.982× [0.968, 1.003] | 782 |
| CPU totale | ms | 0,555 → 0,573 | 1.032× [0.923, 1.104] | 0,629 → 0,630 | 1.002× [0.975, 1.006] | 1,099 |
| CPU utente | µs | 250 → 253 | 1.012× [0.951, 1.072] | 297 → 300 | 1.010× [0.984, 1.024] | 320 |
| Occupazione CPU del processo | % | 101,42 → 101,37 | 0.999× [0.997, 1.009] | 101,36 → 101,17 | 0.998× [0.997, 1.003] | 14,67 |
| RSS corrente a fine telemetria | MiB | 6,797 → 6,766 | 0.995× [0.993, 0.995] | 7 → 6,969 | 0.996× [0.996, 0.998] | 6,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,014 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 8,056 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 990,824 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 89 → 86 | 0.966× [0.956, 0.966] | 102 → 99 | 0.971× [0.971, 0.980] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,797 → 6,766 | 0.995× [0.993, 0.995] | 7 → 6,969 | 0.996× [0.996, 0.998] | 6,688 |
| Intervallo wall della telemetria | ms | 0,547 → 0,566 | 1.033× [0.926, 1.094] | 0,621 → 0,623 | 1.003× [0.979, 1.004] | 7,758 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,962 |
| Preparazione e interruzione del processo figlio | ms | 50,547 → 50,106 | 1.004× [0.967, 1.005] | 70,496 → 71,384 | 1.004× [1.000, 1.026] | 32,993 |
| Riapertura | µs | 265,584 → 267,916 | 1.009× [0.989, 1.071] | 273,417 → 269,875 | 0.991× [0.987, 0.999] | 574,041 |
| Preparazione | ms | 50,547 → 50,106 | 1.004× [0.967, 1.005] | 70,496 → 71,384 | 1.004× [1.000, 1.026] | 32,993 |
| Verifica dei risultati | ms | 1,691 → 1,628 | 1.004× [0.958, 1.057] | 1,920 → 1,929 | 1.001× [0.980, 1.007] | 1,657 |
| Durata totale del recupero nel processo padre | ms | 1,973 → 1,908 | 1.002× [0.965, 1.057] | 2,205 → 2,209 | 1.001× [0.980, 1.005] | 10,431 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,219 → 2,219 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,188 → 8,156 | 0.996× [0.994, 0.998] | 8,375 → 8,375 | 1.000× [0.998, 1.002] | 8,172 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,2778 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 538 → 497 | 1.024× [0.900, 1.095] | 581 → 602 | 1.047× [0.944, 1.052] | 989 |
| CPU totale | ms | 1,980 → 1,918 | 1.002× [0.967, 1.058] | 2,213 → 2,216 | 1.001× [0.981, 1.004] | 2,553 |
| CPU utente | ms | 1,431 → 1,421 | 0.995× [0.993, 1.044] | 1,638 → 1,613 | 0.986× [0.985, 0.993] | 1,564 |
| Occupazione CPU del processo | % | 100,37 → 100,44 | 1.001× [1.000, 1.002] | 100,37 → 100,34 | 1.000× [0.999, 1.000] | 24,38 |
| RSS corrente a fine telemetria | MiB | 8,188 → 8,156 | 0.996× [0.994, 0.998] | 8,375 → 8,375 | 1.000× [0.998, 1.002] | 8,141 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,498 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 5,992 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,903 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 178 → 175 | 0.983× [0.978, 0.989] | 190 → 189 | 0.995× [0.989, 1.000] | 179 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,188 → 8,156 | 0.996× [0.994, 0.998] | 8,375 → 8,375 | 1.000× [0.998, 1.002] | 8,172 |
| Intervallo wall della telemetria | ms | 1,973 → 1,908 | 1.002× [0.965, 1.057] | 2,205 → 2,209 | 1.001× [0.980, 1.005] | 10,431 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 15,953 → 14,913 | 0.883× [0.876, 0.946] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.335,80 → 9.191,53 | 0.986× [0.985, 0.989] | 6.742,04 → 6.816,63 | 1.015× [0.994, 1.025] | 8.694,08 |
| JOIN e aggregazione · frequenza di servizio | op/s | 5.282,16 → 5.395,08 | 1.023× [0.999, 1.066] | 4.069,00 → 4.577,57 | 1.125× [1.124, 1.134] | 5.261,54 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.994,07 → 4.907,32 | 0.974× [0.969, 1.010] | 4.175,54 → 4.222,34 | 1.008× [1.005, 1.015] | 4.528,52 |
| Commit in preparazione | ms | 11,731 → 12,554 | 1.011× [0.991, 1.080] | 11,775 → 12,676 | 1.001× [0.917, 1.148] | 7,580 |
| Caricamento in preparazione | ms | 1,597 → 1,613 | 1.009× [1.004, 1.012] | 1,579 → 1,544 | 0.978× [0.936, 1.031] | 0,530 |
| Preparazione | ms | 56,931 → 55,912 | 0.982× [0.981, 1.130] | 72,565 → 72,040 | 0.973× [0.954, 0.993] | 24,869 |
| Apertura e schema in preparazione | ms | 43,706 → 41,745 | 0.971× [0.955, 1.170] | 42,826 → 42,455 | 0.993× [0.967, 1.003] | 16,758 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 14.610,99 → 18.077,04 | 1.237× [1.230, 1.260] | 7.322,21 → 11.985,32 | 1.634× [1.629, 1.646] | 48.091,49 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.780,57 → 12.664,58 | 0.991× [0.973, 1.000] | 9.545,40 → 9.484,84 | 0.995× [0.990, 1.006] | 10.515,71 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 101,812 → 102,604 | 1.001× [1.000, 1.015] | 142,062 → 141,520 | 0.996× [0.978, 1.005] | 112,334 |
| Scansione completa · P95 | µs | 108,375 → 111,416 | 1.017× [1.011, 1.068] | 150,375 → 147,791 | 0.987× [0.977, 0.988] | 118,917 |
| Scansione completa · minimo dei campioni | µs | 100,791 → 101,458 | 1.007× [1.003, 1.009] | 140,541 → 138,625 | 0.986× [0.977, 1.005] | 110,625 |
| Scansione completa · massimo dei campioni | µs | 191,958 → 198,917 | 1.025× [0.999, 1.123] | 257,834 → 248,417 | 0.963× [0.942, 1.028] | 146 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 181,084 → 176,916 | 0.977× [0.945, 1.006] | 237,896 → 210,480 | 0.878× [0.877, 0.888] | 187,292 |
| JOIN e aggregazione · P95 | µs | 195,833 → 190,166 | 0.973× [0.955, 0.989] | 257,208 → 226,625 | 0.882× [0.856, 0.885] | 196,458 |
| JOIN e aggregazione · minimo dei campioni | µs | 178,500 → 174 | 0.975× [0.953, 1.004] | 235 → 207,167 | 0.876× [0.870, 0.885] | 185,541 |
| JOIN e aggregazione · massimo dei campioni | µs | 306,833 → 303,125 | 0.987× [0.856, 0.988] | 368,209 → 357,625 | 0.956× [0.954, 1.053] | 215,833 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 196,104 → 200,000 | 1.028× [0.989, 1.034] | 235,188 → 231,584 | 0.997× [0.981, 1.001] | 218,083 |
| Ordinamento non indicizzato · P95 | µs | 214,708 → 219,583 | 1.019× [0.987, 1.023] | 255,791 → 251,542 | 0.982× [0.974, 1.006] | 224,750 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 194,250 → 196,916 | 1.020× [0.987, 1.026] | 229,042 → 228,584 | 0.995× [0.989, 1.008] | 216,708 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 244,541 → 243,458 | 0.996× [0.984, 1.007] | 288,958 → 281,917 | 0.965× [0.950, 1.003] | 259,792 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 64,166 → 50,521 | 0.794× [0.760, 0.803] | 130,729 → 76,666 | 0.589× [0.581, 0.603] | 18,771 |
| JOIN di tre tabelle · P95 | µs | 75,916 → 65,584 | 0.844× [0.837, 0.912] | 157,292 → 90,292 | 0.574× [0.530, 0.640] | 27,916 |
| JOIN di tre tabelle · minimo dei campioni | µs | 58,917 → 46,125 | 0.778× [0.768, 0.792] | 125,625 → 71,917 | 0.573× [0.572, 0.579] | 18,166 |
| JOIN di tre tabelle · massimo dei campioni | µs | 138,416 → 128,459 | 0.889× [0.853, 0.955] | 212,959 → 183,458 | 0.861× [0.821, 0.921] | 40,750 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 76,042 → 76,562 | 1.003× [1.002, 1.029] | 102,417 → 103,041 | 1.006× [0.997, 1.015] | 90,625 |
| Funzione finestra di rango · P95 | µs | 84,584 → 81,709 | 0.962× [0.948, 1.036] | 110,834 → 111,042 | 0.995× [0.970, 1.002] | 111,875 |
| Funzione finestra di rango · minimo dei campioni | µs | 75,417 → 75,416 | 0.996× [0.995, 1.041] | 101,375 → 101,250 | 1.002× [0.997, 1.005] | 89,667 |
| Funzione finestra di rango · massimo dei campioni | µs | 98,333 → 106,708 | 1.060× [1.007, 1.102] | 124,833 → 134,042 | 1.038× [0.997, 1.074] | 138,208 |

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
| Potenza media attribuita | W | 1,0118 → 1,0381 | 1.026× [0.994, 1.072] | 0,7028 → 0,7953 | 1.133× [1.119, 1.134] | 0,9709 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,941 → 0,848 | 0.901× [0.853, 0.939] | 1,894 → 1,426 | 0.760× [0.753, 0.760] | 0,252 |
| CPU totale | ms | 14,111 → 13,857 | 0.982× [0.955, 0.997] | 18,664 → 16,987 | 0.910× [0.905, 0.912] | 14,017 |
| CPU utente | ms | 13,170 → 13,009 | 0.988× [0.962, 1.001] | 16,770 → 15,564 | 0.927× [0.923, 0.929] | 13,748 |
| Occupazione CPU del processo | % | 100,07 → 100,06 | 1.000× [1.000, 1.000] | 100,06 → 100,06 | 1.000× [1.000, 1.000] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,266 → 9,297 | 1.003× [0.990, 1.008] | 10,062 → 9,984 | 1.000× [0.991, 1.002] | 7,250 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,268 → 14,376 | 1.008× [0.991, 1.024] | 13,116 → 13,501 | 1.026× [1.021, 1.031] | 13,602 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 83 → 80 | 0.988× [0.899, 1.048] | 92 → 79 | 0.868× [0.848, 0.892] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,266 → 9,297 | 1.003× [0.990, 1.008] | 10,062 → 9,984 | 1.000× [0.991, 1.002] | 7,250 |
| Intervallo wall della telemetria | ms | 14,102 → 13,848 | 0.982× [0.955, 0.997] | 18,653 → 16,977 | 0.910× [0.905, 0.912] | 14,009 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 21,992 → 20,985 | 0.954× [0.954, 0.998] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.005,56 → 1.025,54 | 1.019× [1.011, 1.020] | 814,00 → 825,28 | 1.010× [0.995, 1.019] | 929,10 |
| JOIN e aggregazione · frequenza di servizio | op/s | 315,68 → 315,49 | 0.998× [0.998, 1.017] | 297,34 → 297,57 | 1.002× [0.975, 1.007] | 539,28 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 371,58 → 374,65 | 1.008× [0.997, 1.017] | 348,71 → 345,53 | 0.995× [0.991, 1.011] | 408,74 |
| Commit in preparazione | ms | 16,635 → 15,637 | 0.940× [0.895, 0.993] | 15,905 → 16,618 | 1.006× [0.984, 1.122] | 8,287 |
| Caricamento in preparazione | ms | 3,655 → 3,649 | 1.005× [0.958, 1.019] | 3,615 → 3,708 | 1.030× [0.969, 1.042] | 4,799 |
| Preparazione | ms | 63,471 → 62,213 | 0.991× [0.980, 1.006] | 83,735 → 84,291 | 0.981× [0.963, 1.035] | 30,398 |
| Apertura e schema in preparazione | ms | 43,180 → 42,853 | 0.992× [0.989, 1.055] | 42,221 → 41,883 | 0.990× [0.930, 1.047] | 17,343 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 12.295,08 → 15.408,11 | 1.253× [1.159, 1.292] | 6.583,90 → 10.299,88 | 1.532× [1.515, 1.569] | 40.850,92 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.673,87 → 12.220,74 | 1.023× [1.015, 1.047] | 9.084,89 → 8.852,02 | 0.996× [0.968, 0.997] | 9.820,47 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,961 → 0,939 | 0.987× [0.977, 0.992] | 1,188 → 1,166 | 0.979× [0.975, 1.006] | 1,043 |
| Scansione completa · minimo dei campioni | ms | 0,949 → 0,929 | 0.979× [0.979, 1.006] | 1,173 → 1,161 | 0.990× [0.977, 0.991] | 1,035 |
| Scansione completa · massimo dei campioni | ms | 1,255 → 1,228 | 0.981× [0.954, 0.990] | 1,517 → 1,516 | 1.021× [1.000, 1.024] | 1,293 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 3,153 → 3,133 | 0.993× [0.980, 0.996] | 3,342 → 3,337 | 0.994× [0.988, 1.013] | 1,856 |
| JOIN e aggregazione · minimo dei campioni | ms | 3,097 → 3,101 | 1.003× [0.991, 1.003] | 3,288 → 3,299 | 0.999× [0.998, 1.020] | 1,825 |
| JOIN e aggregazione · massimo dei campioni | ms | 3,359 → 3,415 | 1.017× [0.989, 1.047] | 3,481 → 3,529 | 1.011× [0.987, 1.099] | 1,874 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,694 → 2,646 | 0.983× [0.978, 1.006] | 2,831 → 2,881 | 1.011× [0.995, 1.019] | 2,435 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,601 → 2,584 | 0.987× [0.983, 1.000] | 2,802 → 2,812 | 1.001× [0.985, 1.003] | 2,403 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,799 → 2,766 | 0.996× [0.988, 1.002] | 3,015 → 3,010 | 1.000× [0.976, 1.002] | 2,589 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 73,146 → 56,729 | 0.777× [0.759, 0.870] | 140,146 → 86,354 | 0.598× [0.591, 0.623] | 20,688 |
| JOIN di tre tabelle · minimo dei campioni | µs | 64,375 → 40,708 | 0.734× [0.592, 0.816] | 127,708 → 72,875 | 0.571× [0.547, 0.599] | 16,916 |
| JOIN di tre tabelle · massimo dei campioni | µs | 133,917 → 132,375 | 0.988× [0.942, 1.022] | 211,666 → 181,916 | 0.912× [0.846, 0.940] | 42,291 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 82,750 → 80,875 | 0.977× [0.973, 0.978] | 106,604 → 109,188 | 1.005× [0.993, 1.035] | 96,584 |
| Funzione finestra di rango · minimo dei campioni | µs | 78 → 77,083 | 0.989× [0.963, 1.009] | 104,625 → 106,916 | 1.006× [0.985, 1.039] | 92,917 |
| Funzione finestra di rango · massimo dei campioni | µs | 99,416 → 97,583 | 0.955× [0.910, 1.009] | 127,833 → 133,250 | 1.042× [1.017, 1.098] | 138,625 |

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
| Potenza media attribuita | W | 1,4032 → 1,4094 | 1.002× [1.002, 1.018] | 1,3698 → 1,3669 | 0.998× [0.990, 1.002] | 1,1651 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 16 → 16 | 1.000× [0.941, 1.000] | 0 |
| CPU di sistema | ms | 10,440 → 10,301 | 0.986× [0.979, 0.992] | 11,307 → 11,444 | 1.001× [1.001, 1.026] | 0,521 |
| CPU totale | ms | 60,087 → 59,764 | 0.995× [0.983, 0.996] | 65,519 → 65,593 | 0.993× [0.985, 1.010] | 48,567 |
| CPU utente | ms | 49,658 → 49,463 | 0.996× [0.984, 0.998] | 54,091 → 54,283 | 0.991× [0.982, 1.007] | 48,104 |
| Occupazione CPU del processo | % | 98,56 → 98,54 | 1.000× [0.999, 1.000] | 98,67 → 98,68 | 1.000× [1.000, 1.000] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,344 → 11,312 | 0.993× [0.989, 1.000] | 13,203 → 13,094 | 0.991× [0.988, 0.994] | 9,359 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,031 → 3,031 | 1.000× [1.000, 1.000] | 3,031 → 3,031 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 49,703 → 49,980 | 1.004× [1.004, 1.017] | 45,650 → 45,598 | 1.007× [0.990, 1.015] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 85,586 → 85,482 | 0.998× [0.998, 1.001] | 90,958 → 90,730 | 0.991× [0.987, 1.000] | 56,575 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 129 → 128 | 0.970× [0.961, 0.992] | 137 → 124 | 0.919× [0.864, 0.934] | 166 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,344 → 11,312 | 0.993× [0.989, 1.000] | 13,203 → 13,094 | 0.991× [0.988, 0.994] | 9,359 |
| Intervallo wall della telemetria | ms | 60,988 → 60,650 | 0.996× [0.983, 0.996] | 66,402 → 66,477 | 0.993× [0.985, 1.010] | 48,558 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 87,802 → 88,677 | 1.010× [0.954, 1.032] | 0 |
| Scansione completa · frequenza di servizio | op/s | 98,41 → 95,82 | 0.974× [0.967, 0.996] | 77,00 → 78,38 | 1.018× [0.982, 1.028] | 88,16 |
| JOIN e aggregazione · frequenza di servizio | op/s | 39,82 → 39,33 | 0.989× [0.945, 1.003] | 36,15 → 36,19 | 1.000× [0.993, 1.003] | 42,09 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,21 → 43,70 | 0.989× [0.988, 0.995] | 39,73 → 40,10 | 1.009× [0.987, 1.017] | 29,49 |
| Commit in preparazione | ms | 51,576 → 50,388 | 0.999× [0.950, 1.001] | 51,660 → 51,520 | 1.030× [0.997, 1.063] | 14,111 |
| Caricamento in preparazione | ms | 21,706 → 21,605 | 0.999× [0.984, 1.006] | 22,178 → 22,020 | 0.993× [0.987, 1.005] | 48,571 |
| Preparazione | ms | 116,809 → 115,978 | 0.995× [0.983, 1.005] | 203,494 → 207,547 | 1.017× [0.987, 1.031] | 85,252 |
| Apertura e schema in preparazione | ms | 43,596 → 44,000 | 1.013× [0.983, 1.023] | 42,561 → 43,963 | 1.033× [0.946, 1.099] | 18,655 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 8.136,50 → 8.879,00 | 1.091× [1.075, 1.226] | 4.751,23 → 6.502,30 | 1.376× [1.331, 1.403] | 20.912,04 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.610,12 → 10.459,01 | 0.986× [0.946, 1.023] | 7.978,72 → 8.122,77 | 1.010× [0.998, 1.028] | 7.777,06 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 9,649 → 10,599 | 1.098× [0.997, 1.131] | 13,310 → 12,985 | 0.976× [0.970, 1.078] | 10,889 |
| Scansione completa · minimo dei campioni | ms | 9,508 → 9,393 | 0.999× [0.983, 1.001] | 12,098 → 11,810 | 0.975× [0.973, 0.978] | 10,693 |
| Scansione completa · massimo dei campioni | ms | 11,266 → 11,215 | 0.996× [0.990, 1.014] | 13,699 → 13,516 | 0.997× [0.974, 1.001] | 12,447 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 24,909 → 25,777 | 1.034× [1.022, 1.057] | 27,654 → 27,771 | 1.005× [1.000, 1.006] | 23,783 |
| JOIN e aggregazione · minimo dei campioni | ms | 24,642 → 24,667 | 0.995× [0.989, 1.081] | 27,621 → 27,199 | 0.995× [0.985, 1.002] | 23,704 |
| JOIN e aggregazione · massimo dei campioni | ms | 25,726 → 25,834 | 1.004× [0.979, 1.039] | 27,721 → 27,938 | 1.007× [1.000, 1.012] | 23,898 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,630 → 22,884 | 1.007× [1.007, 1.028] | 25,484 → 24,956 | 0.987× [0.979, 1.010] | 33,873 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,235 → 22,057 | 0.996× [0.989, 1.002] | 24,453 → 24,098 | 0.985× [0.985, 0.994] | 33,524 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,194 → 23,574 | 1.016× [1.011, 1.027] | 25,554 → 25,758 | 1.008× [0.977, 1.035] | 34,534 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 105,792 → 101,583 | 0.872× [0.745, 1.031] | 195,500 → 123,334 | 0.631× [0.626, 0.645] | 45,458 |
| JOIN di tre tabelle · minimo dei campioni | µs | 95,708 → 85,042 | 0.808× [0.749, 0.895] | 170,416 → 118,542 | 0.684× [0.597, 0.713] | 37,125 |
| JOIN di tre tabelle · massimo dei campioni | µs | 165,958 → 153,208 | 0.942× [0.923, 0.956] | 259,333 → 214,417 | 0.864× [0.812, 0.881] | 56,583 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 95,416 → 95,167 | 0.997× [0.977, 1.079] | 122,625 → 121,333 | 0.989× [0.973, 0.993] | 126,083 |
| Funzione finestra di rango · minimo dei campioni | µs | 87,042 → 90,500 | 1.024× [0.958, 1.127] | 118,958 → 118,375 | 0.995× [0.975, 1.001] | 115,708 |
| Funzione finestra di rango · massimo dei campioni | µs | 100,291 → 99,583 | 0.996× [0.979, 1.022] | 133,291 → 129,458 | 0.979× [0.971, 1.018] | 142,417 |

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
| Potenza media attribuita | W | 1,3923 → 1,3800 | 0.990× [0.986, 0.993] | 1,3241 → 1,3303 | 1.004× [0.998, 1.009] | 1,3774 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 15 | 1.000× [1.000, 1.000] | 15 → 15 | 1.000× [0.833, 1.000] | 7 |
| CPU di sistema | ms | 25,580 → 28,051 | 1.093× [1.018, 1.097] | 33,112 → 33,442 | 1.010× [0.987, 1.106] | 12,825 |
| CPU totale | ms | 198,849 → 201,759 | 1.018× [1.013, 1.019] | 223,026 → 222,672 | 0.994× [0.994, 1.013] | 233,346 |
| CPU utente | ms | 172,570 → 174,118 | 1.007× [1.002, 1.019] | 189,697 → 189,219 | 0.995× [0.991, 0.998] | 220,905 |
| Occupazione CPU del processo | % | 98,53 → 98,39 | 0.998× [0.997, 1.000] | 98,36 → 98,41 | 1.002× [1.000, 1.002] | 99,29 |
| RSS corrente a fine telemetria | MiB | 28,375 → 35,953 | 1.267× [0.999, 1.268] | 36,281 → 36,328 | 1.001× [0.999, 1.262] | 26,531 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 13,289 → 13,289 | 1.000× [1.000, 1.000] | 13,289 → 13,289 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 65,847 → 64,807 | 0.981× [0.980, 0.985] | 58,537 → 58,793 | 1.007× [0.987, 1.008] | 20,361 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 280,979 → 283,137 | 1.008× [1.005, 1.011] | 300,599 → 300,795 | 1.001× [0.996, 1.011] | 324,420 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 986 → 1.721 | 1.749× [0.997, 1.752] | 1.722 → 1.719 | 0.998× [0.998, 1.753] | 1.175 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 28,375 → 37,016 | 1.301× [1.006, 1.305] | 37,188 → 37,297 | 1.004× [1.001, 1.294] | 26,531 |
| Intervallo wall della telemetria | ms | 201,816 → 205,055 | 1.019× [1.015, 1.021] | 227,021 → 226,032 | 0.993× [0.992, 1.013] | 234,820 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 10,855 → 10,856 | 1.000× [0.918, 1.016] | 0 |
| Commit in preparazione | ms | 14,091 → 12,716 | 0.959× [0.768, 1.076] | 13,966 → 12,476 | 0.910× [0.851, 1.044] | 8,530 |
| Caricamento in preparazione | ms | 1,863 → 2,001 | 1.074× [0.740, 1.341] | 2,176 → 2,560 | 1.132× [1.071, 1.176] | 1,280 |
| Preparazione | ms | 36,184 → 35,350 | 0.977× [0.873, 1.038] | 48,517 → 46,847 | 0.966× [0.929, 1.009] | 19,349 |
| Apertura e schema in preparazione | ms | 21,084 → 20,162 | 0.958× [0.956, 1.008] | 21,542 → 19,932 | 0.973× [0.919, 1.013] | 9,144 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 3.428,67 → 9.544,79 | 2.784× [2.597, 3.009] | 3.277,67 → 9.087,19 | 2.791× [2.645, 2.799] | 16.816,25 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.851,67 → 5.479,71 | 1.922× [1.836, 2.074] | 2.738,57 → 5.268,42 | 1.916× [1.850, 1.932] | 8.606,99 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.457,90 → 56.983,95 | 1.700× [1.626, 1.816] | 31.942,94 → 53.055,07 | 1.653× [1.637, 1.661] | 165.540,17 |
| Chiave TEXT assente · frequenza di servizio | op/s | 66.598,16 → 295.277,04 | 4.434× [3.995, 5.416] | 62.100,31 → 281.094,70 | 4.526× [4.277, 4.615] | 231.525,96 |
| Intervallo TEXT · frequenza di servizio | op/s | 14.501,95 → 23.290,34 | 1.606× [1.490, 1.651] | 14.164,14 → 22.228,00 | 1.553× [1.535, 1.580] | 61.174,50 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 86,47 → 93,18 | 1.056× [1.022, 1.078] | 87,75 → 87,95 | 1.002× [1.000, 1.015] | 84,90 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 424,37 → 374,47 | 0.882× [0.879, 1.045] | 415,33 → 387,79 | 0.929× [0.823, 0.992] | 53.515,20 |
| UPDATE TEXT · frequenza di servizio | op/s | 72,37 → 75,21 | 1.026× [1.021, 1.039] | 72,44 → 72,48 | 0.986× [0.978, 1.001] | 84,77 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 291 → 103,333 | 0.355× [0.339, 0.368] | 293,313 → 104,042 | 0.353× [0.352, 0.361] | 58,750 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 296,291 → 119,583 | 0.404× [0.299, 0.486] | 342,625 → 124,792 | 0.390× [0.364, 0.410] | 64,125 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 299,375 → 125,959 | 0.421× [0.256, 0.490] | 418,625 → 148,125 | 0.362× [0.353, 0.365] | 68,792 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 287,292 → 102,458 | 0.356× [0.339, 0.366] | 289,333 → 102,833 | 0.355× [0.353, 0.359] | 53,959 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 306,708 → 139 | 0.454× [0.279, 0.530] | 447,250 → 161,958 | 0.391× [0.296, 0.442] | 71,208 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 349,896 → 179,104 | 0.513× [0.491, 0.516] | 351,875 → 179,166 | 0.514× [0.509, 0.515] | 113,520 |
| LIKE TEXT non indicizzato · P95 | µs | 357,375 → 202,333 | 0.566× [0.432, 0.711] | 424,458 → 216,625 | 0.523× [0.507, 0.605] | 126,334 |
| LIKE TEXT non indicizzato · P99 | µs | 368,458 → 224,917 | 0.610× [0.365, 0.757] | 499,834 → 270,417 | 0.541× [0.525, 0.541] | 138,792 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 344,750 → 177,125 | 0.516× [0.493, 0.518] | 346,917 → 177,333 | 0.515× [0.511, 0.516] | 109,708 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 385,125 → 254,375 | 0.672× [0.385, 0.762] | 520,958 → 283,208 | 0.579× [0.538, 0.615] | 159,250 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 28,875 → 15,896 | 0.549× [0.548, 0.564] | 28,708 → 15,917 | 0.554× [0.552, 0.559] | 5,709 |
| Chiave TEXT presente · P95 | µs | 30,625 → 19,292 | 0.631× [0.477, 0.736] | 34,041 → 22,333 | 0.656× [0.595, 0.669] | 6,542 |
| Chiave TEXT presente · P99 | µs | 35,958 → 28,209 | 0.803× [0.485, 0.815] | 55,750 → 32,750 | 0.858× [0.507, 0.885] | 10 |
| Chiave TEXT presente · minimo dei campioni | µs | 28,542 → 15,542 | 0.545× [0.543, 0.560] | 28,209 → 15,500 | 0.549× [0.548, 0.553] | 5,375 |
| Chiave TEXT presente · massimo dei campioni | µs | 126,416 → 140,084 | 1.139× [0.786, 1.495] | 183,250 → 214,667 | 1.150× [1.115, 1.171] | 25,459 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 11,334 → 1,417 | 0.125× [0.118, 0.129] | 11,292 → 1,375 | 0.122× [0.118, 0.122] | 4,250 |
| Chiave TEXT assente · P95 | µs | 12,167 → 1,750 | 0.144× [0.112, 0.171] | 15,542 → 2 | 0.137× [0.124, 0.145] | 4,625 |
| Chiave TEXT assente · P99 | µs | 16,125 → 6,083 | 0.340× [0.263, 0.377] | 19,125 → 5,167 | 0.267× [0.181, 0.285] | 5,584 |
| Chiave TEXT assente · minimo dei campioni | µs | 11,084 → 1,250 | 0.113× [0.113, 0.116] | 11,083 → 1,250 | 0.113× [0.112, 0.117] | 4,083 |
| Chiave TEXT assente · massimo dei campioni | µs | 372,625 → 189,625 | 0.521× [0.339, 0.607] | 447,417 → 206,125 | 0.461× [0.451, 0.490] | 9,125 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 65,812 → 39,667 | 0.603× [0.601, 0.623] | 65,313 → 40,208 | 0.616× [0.613, 0.696] | 16 |
| Intervallo TEXT · P95 | µs | 76,583 → 50,958 | 0.661× [0.566, 0.796] | 85,292 → 59,417 | 0.697× [0.638, 0.759] | 17,625 |
| Intervallo TEXT · P99 | µs | 78,916 → 57,292 | 0.726× [0.518, 0.915] | 105,291 → 62,542 | 0.701× [0.594, 0.717] | 22,542 |
| Intervallo TEXT · minimo dei campioni | µs | 64,292 → 38,750 | 0.601× [0.599, 0.613] | 63,875 → 38,750 | 0.607× [0.603, 0.610] | 15,083 |
| Intervallo TEXT · massimo dei campioni | µs | 90,625 → 63,875 | 0.768× [0.500, 0.881] | 112,208 → 73,292 | 0.644× [0.576, 0.732] | 27,416 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 13,804 → 13,000 | 0.942× [0.936, 0.986] | 13,884 → 13,844 | 1.002× [0.997, 1.007] | 11,895 |
| UPDATE TEXT · P95 | ms | 15,875 → 15,732 | 0.997× [0.990, 0.999] | 15,752 → 15,900 | 1.053× [1.001, 1.069] | 12,029 |
| UPDATE TEXT · P99 | ms | 16,966 → 15,867 | 0.939× [0.935, 1.001] | 16,875 → 16,717 | 0.991× [0.941, 1.053] | 12,109 |
| UPDATE TEXT · minimo dei campioni | ms | 11,039 → 10,884 | 0.998× [0.986, 1.118] | 10,926 → 11,000 | 1.005× [1.004, 1.093] | 9,956 |
| UPDATE TEXT · massimo dei campioni | ms | 20,951 → 15,979 | 0.841× [0.763, 0.955] | 18,084 → 17,870 | 0.931× [0.866, 1.187] | 14,951 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 11,500 → 10,657 | 0.959× [0.927, 0.979] | 11,468 → 11,396 | 0.994× [0.979, 1.010] | 11,872 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,071 → 12,026 | 0.949× [0.906, 1.052] | 12,777 → 12,987 | 1.016× [0.989, 1.017] | 12,023 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 14,542 → 12,519 | 0.928× [0.857, 1.028] | 13,103 → 13,531 | 0.947× [0.866, 1.033] | 12,088 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 9,271 → 8,399 | 0.992× [0.880, 1.061] | 9,260 → 8,935 | 0.963× [0.957, 1.141] | 9,949 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 18,278 → 13,010 | 0.745× [0.689, 0.979] | 16,236 → 13,797 | 0.790× [0.756, 1.426] | 14,931 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,285 → 2,532 | 1.046× [0.913, 1.122] | 2,325 → 2,431 | 1.045× [0.961, 1.212] | 0,019 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,429 → 4,694 | 1.060× [1.013, 1.713] | 3,804 → 4,661 | 1.145× [0.862, 1.555] | 0,026 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,932 → 5,243 | 1.039× [1.020, 1.221] | 4,767 → 5,208 | 1.093× [1.090, 1.181] | 0,035 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,399 → 1,432 | 1.029× [0.995, 1.032] | 1,404 → 1,423 | 1.013× [1.012, 1.019] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,043 → 5,415 | 1.079× [1.017, 1.236] | 4,850 → 5,318 | 1.083× [1.080, 1.168] | 0,049 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,375 → 9,938 | 0.958× [0.941, 1.028] | 10,672 → 10,578 | 1.018× [0.918, 1.018] | 0,266 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,008 → 3,056 | 0.762× [0.762, 0.762] | 3,940 → 3,012 | 0.764× [0.764, 0.764] | 14,113 |
| Potenza media attribuita | W | 0,1696 → 0,1219 | 0.733× [0.675, 0.752] | 0,1644 → 0,1295 | 0.748× [0.621, 0.801] | 0,0340 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.439 → 1.424 | 0.997× [0.989, 1.006] | 1.432 → 1.434 | 1.001× [0.999, 1.018] | 1.243 |
| CPU di sistema | ms | 195,409 → 190,893 | 0.937× [0.858, 1.129] | 177,618 → 187,886 | 1.058× [1.009, 1.212] | 51,710 |
| CPU totale | ms | 413,347 → 395,015 | 0.922× [0.854, 0.983] | 418,590 → 393,807 | 0.949× [0.913, 1.052] | 84,132 |
| CPU utente | ms | 232,690 → 204,122 | 0.877× [0.851, 0.908] | 230,920 → 204,297 | 0.868× [0.830, 0.941] | 31,740 |
| Occupazione CPU del processo | % | 27,98 → 27,60 | 0.986× [0.899, 1.036] | 27,59 → 27,41 | 0.964× [0.940, 1.058] | 6,96 |
| RSS corrente a fine telemetria | MiB | 9,688 → 9,844 | 1.015× [1.011, 1.023] | 9,812 → 9,922 | 1.011× [0.980, 1.029] | 7,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 39,453 → 30,078 | 0.762× [0.762, 0.762] | 39,957 → 30,547 | 0.764× [0.764, 0.764] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 26,702 → 21,785 | 0.803× [0.802, 0.816] | 26,995 → 21,259 | 0.777× [0.769, 0.787] | 2,417 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 250,629 → 167,980 | 0.685× [0.641, 0.715] | 243,346 → 180,436 | 0.736× [0.617, 0.778] | 39,930 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 85 → 94 | 1.106× [1.000, 1.297] | 91 → 92 | 1.055× [0.882, 1.136] | 33 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,688 → 9,844 | 1.015× [1.011, 1.023] | 9,812 → 9,922 | 1.011× [0.980, 1.029] | 7,672 |
| Intervallo wall della telemetria | s | 1,478 → 1,381 | 0.949× [0.934, 0.951] | 1,480 → 1,437 | 0.984× [0.971, 0.994] | 1,209 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,386 → 11,461 | 0.995× [0.971, 1.092] | 0 |
| Commit in preparazione | ms | 25,804 → 25,067 | 0.971× [0.883, 1.025] | 26,557 → 24,385 | 0.924× [0.891, 1.020] | 16,607 |
| Caricamento in preparazione | ms | 13,679 → 12,547 | 0.917× [0.891, 1.030] | 12,044 → 12,199 | 0.998× [0.927, 1.045] | 11,384 |
| Preparazione | ms | 59,403 → 57,741 | 0.981× [0.964, 1.000] | 68,240 → 68,542 | 0.979× [0.973, 1.008] | 37,329 |
| Apertura e schema in preparazione | ms | 19,190 → 20,092 | 1.043× [1.034, 1.047] | 20,884 → 20,350 | 0.981× [0.957, 1.162] | 9,339 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 353,24 → 1.045,42 | 2.963× [2.958, 2.993] | 352,33 → 1.048,55 | 2.980× [2.943, 3.002] | 1.999,10 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 294,39 → 585,60 | 1.982× [1.979, 1.995] | 294,09 → 586,96 | 1.989× [1.945, 2.045] | 1.022,77 |
| Chiave TEXT presente · frequenza di servizio | op/s | 27.902,21 → 33.395,84 | 1.197× [1.164, 1.221] | 28.025,81 → 34.317,56 | 1.221× [1.212, 1.239] | 100.292,35 |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.542,15 → 14.905,93 | 2.694× [2.690, 2.748] | 5.732,92 → 14.581,72 | 2.537× [2.523, 2.715] | 201.428,13 |
| Intervallo TEXT · frequenza di servizio | op/s | 14.419,16 → 22.616,89 | 1.571× [1.550, 1.593] | 14.495,82 → 22.657,68 | 1.563× [1.515, 1.570] | 53.291,98 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 84,26 → 84,66 | 0.996× [0.962, 1.071] | 76,91 → 77,10 | 1.014× [0.996, 1.033] | 77,13 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 94,30 → 93,71 | 0.996× [0.979, 1.011] | 94,28 → 93,28 | 0.997× [0.968, 1.003] | 80.107,02 |
| UPDATE TEXT · frequenza di servizio | op/s | 44,50 → 44,60 | 1.003× [0.970, 1.035] | 42,24 → 42,23 | 0.999× [0.993, 1.017] | 77,05 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | ms | 2,826 → 0,951 | 0.337× [0.332, 0.337] | 2,831 → 0,951 | 0.336× [0.331, 0.339] | 0,502 |
| Uguaglianza TEXT non indicizzata · P95 | ms | 2,860 → 0,969 | 0.339× [0.339, 0.341] | 2,869 → 0,972 | 0.336× [0.334, 0.349] | 0,522 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 2,804 → 0,944 | 0.337× [0.335, 0.337] | 2,811 → 0,944 | 0.336× [0.332, 0.339] | 0,453 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 2,901 → 0,990 | 0.343× [0.328, 0.353] | 2,890 → 1,004 | 0.347× [0.347, 0.349] | 0,629 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 3,386 → 1,696 | 0.502× [0.499, 0.506] | 3,388 → 1,694 | 0.503× [0.487, 0.514] | 0,968 |
| LIKE TEXT non indicizzato · P95 | ms | 3,445 → 1,748 | 0.510× [0.507, 0.513] | 3,457 → 1,734 | 0.497× [0.493, 0.514] | 1,018 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,359 → 1,681 | 0.506× [0.499, 0.507] | 3,361 → 1,684 | 0.503× [0.489, 0.514] | 0,955 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 3,586 → 1,854 | 0.515× [0.495, 0.532] | 3,544 → 1,844 | 0.525× [0.516, 0.526] | 1,110 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 31,250 → 24,771 | 0.810× [0.773, 0.816] | 31,646 → 24,958 | 0.791× [0.776, 0.797] | 7,479 |
| Chiave TEXT presente · P95 | µs | 41,083 → 31,584 | 0.767× [0.767, 1.039] | 36,459 → 32,625 | 0.864× [0.818, 0.901] | 14,458 |
| Chiave TEXT presente · minimo dei campioni | µs | 27,417 → 16,250 | 0.588× [0.585, 0.594] | 27,792 → 16,333 | 0.588× [0.588, 0.589] | 6,750 |
| Chiave TEXT presente · massimo dei campioni | µs | 122,959 → 140,625 | 1.142× [1.007, 1.144] | 112,417 → 117,667 | 1.072× [1.020, 1.081] | 41,500 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 12,958 → 1,625 | 0.125× [0.124, 0.127] | 13,042 → 1,625 | 0.126× [0.118, 0.126] | 4,604 |
| Chiave TEXT assente · P95 | µs | 15,167 → 8 | 0.434× [0.433, 0.585] | 14,584 → 7,833 | 0.563× [0.414, 0.586] | 5,833 |
| Chiave TEXT assente · minimo dei campioni | µs | 12,833 → 1,458 | 0.114× [0.106, 0.118] | 12,875 → 1,458 | 0.113× [0.109, 0.115] | 4,417 |
| Chiave TEXT assente · massimo dei campioni | ms | 3,352 → 1,304 | 0.388× [0.379, 0.389] | 3,237 → 1,335 | 0.413× [0.384, 0.415] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 67,584 → 40,979 | 0.606× [0.605, 0.639] | 66,916 → 41,271 | 0.618× [0.614, 0.633] | 18,104 |
| Intervallo TEXT · P95 | µs | 78,833 → 59,083 | 0.750× [0.687, 0.754] | 79,541 → 60 | 0.747× [0.735, 0.754] | 23,208 |
| Intervallo TEXT · minimo dei campioni | µs | 37,958 → 26,667 | 0.703× [0.695, 0.716] | 37,875 → 26,917 | 0.711× [0.686, 0.718] | 16,833 |
| Intervallo TEXT · massimo dei campioni | µs | 101,750 → 64,584 | 0.632× [0.628, 0.706] | 97,833 → 66,625 | 0.713× [0.677, 0.714] | 30,583 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 22,683 → 22,038 | 0.971× [0.955, 1.033] | 22,983 → 22,952 | 1.001× [0.999, 1.002] | 11,992 |
| UPDATE TEXT · P95 | ms | 23,805 → 23,946 | 1.006× [1.003, 1.037] | 27,969 → 24,936 | 0.889× [0.814, 1.201] | 16,744 |
| UPDATE TEXT · minimo dei campioni | ms | 20,839 → 20,878 | 0.998× [0.955, 1.005] | 21,057 → 21,041 | 0.998× [0.963, 1.095] | 10,869 |
| UPDATE TEXT · massimo dei campioni | ms | 23,944 → 24,180 | 1.010× [0.984, 1.012] | 34,945 → 34,937 | 1.000× [0.979, 1.010] | 17,888 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,007 → 11,696 | 0.974× [0.914, 1.037] | 12,469 → 12,398 | 0.992× [0.972, 0.998] | 11,986 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,300 → 13,283 | 0.975× [0.968, 1.070] | 15,792 → 14,164 | 0.894× [0.708, 1.338] | 16,738 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 10,154 → 10,057 | 0.968× [0.937, 1.053] | 10,709 → 10,480 | 0.943× [0.936, 1.182] | 10,846 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,582 → 13,632 | 1.004× [0.975, 1.034] | 24,302 → 24,186 | 0.995× [0.959, 0.996] | 17,880 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,602 → 10,629 | 1.001× [0.992, 1.028] | 10,524 → 10,696 | 1.020× [0.996, 1.034] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,802 → 10,835 | 1.003× [0.991, 1.033] | 10,764 → 10,965 | 1.008× [0.968, 1.028] | 0,027 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,289 → 10,313 | 1.001× [0.988, 1.027] | 10,332 → 10,466 | 1.013× [1.011, 1.040] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,960 → 11,053 | 1.017× [1.002, 1.040] | 10,857 → 11,135 | 1.023× [0.764, 1.042] | 0,030 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,500 → 4,500 | 1.000× [1.000, 1.000] | 6,953 → 6,953 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,993 → 8,571 | 0.953× [0.953, 0.953] | 6,513 → 6,253 | 0.960× [0.960, 0.960] | 0,284 |
| Potenza media attribuita | W | 0,7930 → 0,7142 | 0.901× [0.881, 0.919] | 0,7866 → 0,7096 | 0.909× [0.902, 0.911] | 0,1855 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 345 → 346 | 1.003× [0.959, 1.015] | 373 → 371 | 0.954× [0.942, 1.072] | 284 |
| CPU di sistema | ms | 66,586 → 64,487 | 0.980× [0.946, 0.989] | 69,683 → 68,664 | 0.981× [0.975, 0.985] | 8,628 |
| CPU totale | ms | 369,460 → 296,625 | 0.801× [0.794, 0.811] | 379,876 → 309,034 | 0.814× [0.799, 0.822] | 57,078 |
| CPU utente | ms | 302,708 → 230,305 | 0.760× [0.759, 0.774] | 309,388 → 240,275 | 0.777× [0.760, 0.785] | 48,099 |
| Occupazione CPU del processo | % | 62,15 → 57,08 | 0.909× [0.906, 0.940] | 61,34 → 56,60 | 0.924× [0.923, 0.928] | 18,42 |
| RSS corrente a fine telemetria | MiB | 17,859 → 18,031 | 1.010× [1.007, 1.013] | 18,156 → 18,250 | 1.003× [1.002, 1.024] | 12,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 40,469 → 38,570 | 0.953× [0.953, 0.953] | 45,285 → 43,480 | 0.960× [0.960, 0.960] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 68,078 → 74,227 | 1.091× [1.064, 1.118] | 73,119 → 79,848 | 1.089× [1.084, 1.110] | 1,765 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 471,385 → 371,166 | 0.787× [0.783, 0.789] | 487,193 → 387,413 | 0.795× [0.787, 0.807] | 57,496 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 213 → 224 | 1.043× [0.996, 1.052] | 234 → 237 | 1.017× [0.996, 1.094] | 222 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 17,859 → 18,031 | 1.010× [1.007, 1.013] | 18,156 → 18,250 | 1.003× [1.002, 1.024] | 12,812 |
| Intervallo wall della telemetria | ms | 594,450 → 519,628 | 0.874× [0.852, 0.896] | 619,331 → 544,538 | 0.882× [0.865, 0.886] | 309,882 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 98,832 → 78,488 | 0.794× [0.794, 0.794] | 102,440 → 100,029 | 0.976× [0.976, 0.976] | 82,478 |
| Consolidamento | ms | 0 → 0 | — | 11,531 → 11,597 | 1.006× [1.006, 1.006] | 0 |
| Caricamento SQL | ms | 28,520 → 23,872 | 0.837× [0.837, 0.837] | 29,987 → 28,435 | 0.948× [0.948, 0.948] | 105,078 |
| Durata totale del caricamento | ms | 148,948 → 122,130 | 0.820× [0.820, 0.820] | 164,791 → 161,847 | 0.982× [0.982, 0.982] | 198,378 |
| Lettura del payload logico | GiB/s | 2,477 → 2,295 | 0.926× [0.926, 0.926] | 2,280 → 2,270 | 0.996× [0.996, 0.996] | 2,299 |
| Lettura logica con aperture e verifica | GiB/s | 2,090 → 1,859 | 0.889× [0.889, 0.889] | 1,857 → 1,858 | 1.001× [1.001, 1.001] | 1,775 |
| Scansione e materializzazione | ms | 12,614 → 13,618 | 1.080× [1.080, 1.080] | 13,707 → 13,765 | 1.004× [1.004, 1.004] | 13,594 |
| Aperture durante scansione | µs | 259,625 → 310,500 | 1.196× [1.196, 1.196] | 283,500 → 281,125 | 0.992× [0.992, 0.992] | 577,625 |
| Durata totale della scansione | ms | 14,950 → 16,811 | 1.124× [1.124, 1.124] | 16,830 → 16,815 | 0.999× [0.999, 0.999] | 17,604 |
| Preparazione | ms | 21,542 → 19,700 | 0.915× [0.915, 0.915] | 20,767 → 21,727 | 1.046× [1.046, 1.046] | 10,388 |
| Verifica dei risultati | ms | 2,031 → 2,801 | 1.379× [1.379, 1.379] | 2,757 → 2,689 | 0.975× [0.975, 0.975] | 2,979 |
| Durata totale del carico | ms | 163,898 → 138,941 | 0.848× [0.848, 0.848] | 181,621 → 178,663 | 0.984× [0.984, 0.984] | 215,982 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 40,266 → 40,266 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 40,219 → 40,219 | 1.000× [1.000, 1.000] | 40,266 → 40,266 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,792 → 3,790 | 0.999× [0.999, 0.999] | 3,791 → 3,788 | 0.999× [0.999, 0.999] | 1,885 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,766 → 4,764 | 0.999× [0.999, 0.999] | 4,771 → 4,766 | 0.999× [0.999, 0.999] | 1,893 |
| Potenza media attribuita | W | 0,5723 → 0,6367 | 1.113× [1.113, 1.113] | 0,5228 → 0,5249 | 1.004× [1.004, 1.004] | 1,0934 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 43 → 45 | 1.047× [1.047, 1.047] | 70 → 58 | 0.829× [0.829, 0.829] | 40 |
| CPU totale per riga logica del carico | ns/riga | 466.621,09 → 385.781,25 | 0.827× [0.827, 0.827] | 497.714,84 → 481.773,44 | 0.968× [0.968, 0.968] | 745.031,25 |
| CPU di sistema | ms | 75,164 → 56,245 | 0.748× [0.748, 0.748] | 82,622 → 78,598 | 0.951× [0.951, 0.951] | 166,828 |
| CPU totale | ms | 119,455 → 98,760 | 0.827× [0.827, 0.827] | 127,415 → 123,334 | 0.968× [0.968, 0.968] | 190,728 |
| CPU utente | ms | 44,291 → 42,515 | 0.960× [0.960, 0.960] | 44,793 → 44,736 | 0.999× [0.999, 0.999] | 23,900 |
| Occupazione CPU del processo | % | 72,88 → 71,08 | 0.975× [0.975, 0.975] | 70,15 → 69,03 | 0.984× [0.984, 0.984] | 88,31 |
| RSS corrente a fine telemetria | MiB | 55,422 → 55,406 | 1.000× [1.000, 1.000] | 55,453 → 55,484 | 1.001× [1.001, 1.001] | 45,250 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 152,516 → 152,438 | 0.999× [0.999, 0.999] | 152,660 → 152,520 | 0.999× [0.999, 0.999] | 60,570 |
| Velocità di scrittura attribuita | GiB/s | 0,909 → 1,071 | 1.179× [1.179, 1.179] | 0,821 → 0,834 | 1.016× [1.016, 1.016] | 0,274 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 3,001 → 2,831 | 0.943× [0.943, 0.943] | 3,038 → 3,001 | 0.988× [0.988, 0.988] | 7,557 |
| Energia attribuita | mJ | 93,797 → 88,463 | 0.943× [0.943, 0.943] | 94,945 → 93,785 | 0.988× [0.988, 0.988] | 236,161 |
| Energia attribuita per riga logica del carico | nJ/riga | 366.393,80 → 345.559,88 | 0.943× [0.943, 0.943] | 370.880,58 → 366.345,93 | 0.988× [0.988, 0.988] | 922.505,12 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.202 → 3.202 | 1.000× [1.000, 1.000] | 3.204 → 3.207 | 1.001× [1.001, 1.001] | 2.562 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 55,422 → 55,406 | 1.000× [1.000, 1.000] | 55,453 → 55,484 | 1.001× [1.001, 1.001] | 45,266 |
| Intervallo wall della telemetria | ms | 163,898 → 138,941 | 0.848× [0.848, 0.848] | 181,621 → 178,663 | 0.984× [0.984, 0.984] | 215,982 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,248 → 3,145 | 0.968× [0.968, 0.968] | 5,952 → 6,098 | 1.024× [1.024, 1.024] | 3,100 |
| Consolidamento | ms | 0 → 0 | — | 634,205 → 631,528 | 0.996× [0.996, 0.996] | 0 |
| Caricamento SQL | s | 0,913 → 0,895 | 0.980× [0.980, 0.980] | 0,906 → 0,904 | 0.998× [0.998, 0.998] | 3,349 |
| Durata totale del caricamento | s | 4,818 → 4,681 | 0.971× [0.971, 0.971] | 8,126 → 8,370 | 1.030× [1.030, 1.030] | 6,789 |
| Lettura del payload logico | GiB/s | 2,968 → 2,913 | 0.982× [0.982, 0.982] | 3,204 → 3,081 | 0.961× [0.961, 0.961] | 3,462 |
| Lettura logica con aperture e verifica | GiB/s | 2,307 → 2,265 | 0.982× [0.982, 0.982] | 2,490 → 2,394 | 0.962× [0.962, 0.962] | 2,570 |
| Scansione e materializzazione | ms | 336,927 → 343,258 | 1.019× [1.019, 1.019] | 312,066 → 324,595 | 1.040× [1.040, 1.040] | 288,809 |
| Aperture durante scansione | ms | 9,233 → 9,295 | 1.007× [1.007, 1.007] | 8,609 → 8,981 | 1.043× [1.043, 1.043] | 16,782 |
| Durata totale della scansione | ms | 433,547 → 441,472 | 1.018× [1.018, 1.018] | 401,669 → 417,645 | 1.040× [1.040, 1.040] | 389,073 |
| Preparazione | ms | 654,821 → 638,707 | 0.975× [0.975, 0.975] | 631,677 → 734,570 | 1.163× [1.163, 1.163] | 324,479 |
| Verifica dei risultati | ms | 84,580 → 86,260 | 1.020× [1.020, 1.020] | 78,856 → 81,746 | 1.037× [1.037, 1.037] | 72,284 |
| Durata totale del carico | s | 5,252 → 5,122 | 0.975× [0.975, 0.975] | 8,528 → 8,787 | 1.030× [1.030, 1.030] | 7,178 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 1,258 → 1,258 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,257 → 1,257 | 1.000× [1.000, 1.000] | 1,258 → 1,258 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,792 → 3,790 | 0.999× [0.999, 0.999] | 3,791 → 3,788 | 0.999× [0.999, 0.999] | 2,024 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,766 → 4,764 | 0.999× [0.999, 0.999] | 4,771 → 4,766 | 0.999× [0.999, 0.999] | 2,032 |
| Potenza media attribuita | W | 0,5558 → 0,5659 | 1.018× [1.018, 1.018] | 0,3418 → 0,3293 | 0.964× [0.964, 0.964] | 1,0157 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.543 → 1.450 | 0.940× [0.940, 0.940] | 1.895 → 1.855 | 0.979× [0.979, 0.979] | 1.170 |
| CPU totale per riga logica del carico | ns/riga | 471.478,03 → 459.277,95 | 0.974× [0.974, 0.974] | 460.646,85 → 456.127,93 | 0.990× [0.990, 0.990] | 710.664,06 |
| CPU di sistema | s | 2,455 → 2,364 | 0.963× [0.963, 0.963] | 2,376 → 2,337 | 0.983× [0.983, 0.983] | 5,102 |
| CPU totale | s | 3,862 → 3,762 | 0.974× [0.974, 0.974] | 3,774 → 3,737 | 0.990× [0.990, 0.990] | 5,822 |
| CPU utente | s | 1,407 → 1,398 | 0.994× [0.994, 0.994] | 1,397 → 1,400 | 1.002× [1.002, 1.002] | 0,720 |
| Occupazione CPU del processo | % | 73,55 → 73,45 | 0.999× [0.999, 0.999] | 44,25 → 42,52 | 0.961× [0.961, 0.961] | 81,11 |
| RSS corrente a fine telemetria | MiB | 56,328 → 56,203 | 0.998× [0.998, 0.998] | 56,641 → 56,188 | 0.992× [0.992, 0.992] | 46,422 |
| Byte letti attribuiti dal sistema | KiB | 212 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 152 |
| Velocità di lettura attribuita | KiB/s | 40,369 → 0 | 0.000× [0.000, 0.000] | 0 → 0 | — | 21,177 |
| Byte scritti attribuiti dal sistema | GiB | 4,766 → 4,764 | 0.999× [0.999, 0.999] | 4,771 → 4,766 | 0.999× [0.999, 0.999] | 2,032 |
| Velocità di scrittura attribuita | MiB/s | 929,344 → 952,345 | 1.025× [1.025, 1.025] | 572,863 → 555,417 | 0.970× [0.970, 0.970] | 289,891 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,919 → 2,898 | 0.993× [0.993, 0.993] | 2,914 → 2,894 | 0.993× [0.993, 0.993] | 7,291 |
| Energia attribuita | J | 2,919 → 2,898 | 0.993× [0.993, 0.993] | 2,914 → 2,894 | 0.993× [0.993, 0.993] | 7,291 |
| Energia attribuita per riga logica del carico | nJ/riga | 356.278,28 → 353.810,43 | 0.993× [0.993, 0.993] | 355.756,26 → 353.260,89 | 0.993× [0.993, 0.993] | 889.954,39 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.260 → 3.253 | 0.998× [0.998, 0.998] | 3.280 → 3.252 | 0.991× [0.991, 0.991] | 2.916 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,328 → 56,203 | 0.998× [0.998, 0.998] | 56,641 → 56,188 | 0.992× [0.992, 0.992] | 46,438 |
| Intervallo wall della telemetria | s | 5,252 → 5,122 | 0.975× [0.975, 0.975] | 8,528 → 8,787 | 1.030× [1.030, 1.030] | 7,178 |
