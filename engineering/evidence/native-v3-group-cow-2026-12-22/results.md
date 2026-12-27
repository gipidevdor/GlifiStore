# Qualificazione appaiata di concorrenza, commit e letture V3

355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `09592a75dd59c50775326f46dcb464c738d22ab7`. Manifesto candidato `da3cdf1ccfbd8d971d18f527feebce987d036712011324c390633d81e0cb7633`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 464.092,12 → 444.915,14 | 0.961× [0.959, 0.965] | 373.073,09 → 365.760,59 | 1.003× [0.971, 1.025] | 357.139,24 |
| Lettura completata · P50 | µs | 18,042 → 18,666 | 1.047× [0.995, 1.062] | 24,667 → 24,875 | 1.010× [1.007, 1.014] | 15,438 |
| Lettura completata · P99 | µs | 57,625 → 60,667 | 1.056× [0.946, 1.071] | 92,667 → 85,958 | 0.928× [0.802, 0.973] | 86,917 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 708,33 → 712,93 | 1.008× [0.980, 1.014] | 739,74 → 743,27 | 0.996× [0.995, 1.036] | 618,42 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11,047 | 1.001× [1.000, 1.004] | 12,469 → 12,438 | 0.999× [0.994, 1.001] | 8,297 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 90,51 → 86,14 | 0.944× [0.899, 1.025] | 85,66 → 94,54 | 1.030× [1.023, 1.151] | 323,37 |
| Operazioni completate, checkpoint finale incluso | op/s | 724,09 → 689,16 | 0.944× [0.899, 1.025] | 685,25 → 756,34 | 1.030× [1.023, 1.151] | 2.586,95 |
| Letture completate | op/s | 633,58 → 603,01 | 0.944× [0.899, 1.025] | 599,59 → 661,80 | 1.030× [1.023, 1.151] | 2.337,57 |
| Scrittura completata · P95 | ms | 12,011 → 12,963 | 1.081× [0.935, 1.082] | 13,003 → 12,985 | 1.001× [0.997, 1.001] | 4,046 |
| Lettura completata · P99 | µs | 361,541 → 395,833 | 0.946× [0.804, 1.150] | 432,917 → 478,666 | 0.986× [0.942, 1.106] | 138,667 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 10,05 → 10,22 | 0.986× [0.961, 1.131] | 10,58 → 10,86 | 1.002× [0.923, 1.215] | 8,69 |
| Picco RSS del processo a fine telemetria | MiB | 10,797 → 10,828 | 1.006× [0.999, 1.007] | 12,031 → 11,984 | 0.996× [0.987, 1.009] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 348.785,6 → 350.160,3 | 1.010× [0.981, 1.013] | 347.538,2 → 347.821,0 | 0.995× [0.990, 1.013] | 311.431,1 |
| Commit e checkpoint | ms | 597,833 → 587,386 | 1.092× [0.927, 1.109] | 580,481 → 582,158 | 1.014× [0.984, 1.015] | 108,593 |
| Righe durevoli | righe/s | 287.846,0 → 286.853,5 | 0.996× [0.990, 0.997] | 290.931,7 → 288.994,5 | 0.994× [0.993, 1.008] | 301.574,3 |
| Righe, tutte le fasi previste | righe/s | 287.846,0 → 286.853,5 | 0.996× [0.990, 0.997] | 215.629,9 → 214.569,0 | 0.995× [0.956, 1.010] | 301.574,3 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 240,469 → 240,469 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,631 → 5,631 | 1.000× [0.997, 1.006] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,875 |
| Riapertura | ms | 0,349 → 0,363 | 1.041× [0.897, 1.272] | 0,328 → 0,344 | 1.093× [0.987, 1.223] | 1,040 |
| SUM filtrata · prima chiamata | ms | 74,777 → 82,374 | 1.091× [1.027, 1.152] | 73,869 → 75,933 | 0.988× [0.970, 1.028] | 58,873 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 169,708 → 175,917 | 1.037× [0.950, 1.058] | 328,208 → 332,416 | 1.013× [0.984, 1.048] | 171,250 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,583 → 2,333 | 1.037× [0.783, 1.113] | 2,750 → 2,208 | 0.803× [0.457, 0.917] | 22,500 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,158 → 10,768 | 1.060× [0.991, 1.084] | 13,107 → 13,154 | 0.993× [0.951, 1.066] | 10,652 |
| Ordinamento non indicizzato · P50 | ms | 22,818 → 23,215 | 1.017× [0.988, 1.028] | 25,538 → 25,359 | 0.994× [0.951, 1.032] | 33,775 |
| JOIN e aggregazione · P50 | ms | 20,603 → 21,607 | 1.049× [1.022, 1.060] | 23,280 → 23,387 | 1.024× [0.927, 1.054] | 23,696 |
| JOIN di tre tabelle · P50 | µs | 77,708 → 90,500 | 1.165× [1.120, 1.271] | 115,958 → 118,208 | 0.995× [0.895, 1.258] | 48,875 |
| Funzione finestra di rango · P50 | µs | 98,250 → 99,250 | 0.960× [0.958, 1.061] | 122,750 → 123,125 | 0.964× [0.963, 1.019] | 131,083 |
| Picco RSS del processo a fine telemetria | MiB | 37,203 → 37,297 | 1.003× [1.000, 1.003] | 37,422 → 37,547 | 1.004× [1.003, 1.004] | 26,562 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,408 → 5,661 | 1.284× [1.284, 1.284] | 7,782 → 7,840 | 1.007× [1.007, 1.007] | 6,655 |
| Durata totale della scansione | ms | 481,637 → 427,000 | 0.887× [0.887, 0.887] | 410,081 → 407,754 | 0.994× [0.994, 0.994] | 426,607 |
| Lettura logica con aperture e verifica | GiB/s | 2,076 → 2,342 | 1.128× [1.128, 1.128] | 2,439 → 2,452 | 1.006× [1.006, 1.006] | 2,344 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,133 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,384 → 4,388 | 1.001× [1.001, 1.001] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,033 |
| Picco RSS del processo a fine telemetria | MiB | 58,609 → 56,500 | 0.964× [0.964, 0.964] | 56,547 → 56,484 | 0.999× [0.999, 0.999] | 45,719 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,737 → 2,752 | 1.005× [1.005, 1.005] | 2,744 → 2,735 | 0.997× [0.997, 0.997] | 7,179 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,958 |
| Operazioni completate (totale) | op/s | 141.992,19 → 140.578,86 | 0.994× [0.973, 1.113] | 81.222,55 → 80.358,90 | 0.989× [0.984, 1.005] | 251.699,96 |
| Letture completate | op/s | 141.992,19 → 140.578,86 | 0.994× [0.973, 1.113] | 81.222,55 → 80.358,90 | 0.989× [0.984, 1.005] | 251.699,96 |
| Lettura completata · frequenza di servizio | op/s | 146.299,84 → 144.998,05 | 0.992× [0.971, 1.113] | 82.697,30 → 81.856,69 | 0.989× [0.985, 1.007] | 267.257,97 |
| Preparazione | ms | 28,673 → 24,836 | 0.915× [0.731, 0.957] | 46,994 → 45,834 | 0.975× [0.912, 1.186] | 19,490 |
| Durata totale del carico | ms | 1,803 → 1,821 | 1.006× [0.899, 1.028] | 3,152 → 3,186 | 1.011× [0.995, 1.016] | 1,017 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,312 → 11,416 | 1.007× [1.007, 1.017] | 18,896 → 19,312 | 1.058× [0.965, 1.166] | 3,625 |
| Lettura completata · P95 | µs | 13,958 → 14,625 | 1.003× [0.944, 1.054] | 25,792 → 25,584 | 1.010× [0.986, 1.013] | 4 |
| Lettura completata · P99 | µs | 19,416 → 20,750 | 1.080× [0.799, 1.092] | 38,875 → 39,208 | 1.011× [0.983, 1.026] | 6,291 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,916 | 1.000× [1.000, 1.047] | 0,916 → 0,917 | 1.001× [1.001, 1.048] | 3,458 |
| Lettura completata · massimo dei campioni | µs | 36,708 → 36,584 | 0.993× [0.796, 1.067] | 68,167 → 67,125 | 1.001× [0.974, 1.024] | 14,083 |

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
| Picco RSS | MiB | 9,438 → 9,422 | 0.998× [0.995, 1.000] | 9,906 → 9,922 | 1.002× [1.002, 1.003] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1012 → 1,0949 | 0.996× [0.984, 1.284] | 1,0965 → 1,0914 | 0.997× [0.989, 1.039] | 1,3808 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 1 | 1.000× [0.500, 1.000] | 2 → 1 | 0.500× [0.500, 1.000] | 1 |
| CPU di sistema | µs | 395 → 400 | 1.013× [0.907, 1.028] | 324 → 341 | 1.052× [1.006, 1.063] | 327 |
| CPU totale | ms | 1,831 → 1,851 | 1.005× [0.902, 1.028] | 3,163 → 3,217 | 1.018× [0.994, 1.018] | 1,042 |
| CPU utente | ms | 1,436 → 1,449 | 1.003× [0.900, 1.028] | 2,846 → 2,876 | 1.013× [0.992, 1.014] | 0,721 |
| Occupazione CPU del processo | % | 101,46 → 101,52 | 1.001× [1.000, 1.003] | 100,75 → 101,03 | 1.002× [0.999, 1.007] | 102,35 |
| RSS corrente a fine telemetria | MiB | 9,344 → 9,328 | 0.998× [0.995, 1.000] | 9,797 → 9,812 | 1.002× [1.002, 1.003] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 1,972 → 1,994 | 1.012× [1.002, 1.154] | 3,451 → 3,475 | 1.005× [0.991, 1.050] | 1,414 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 14 → 16 | 1.143× [1.133, 1.143] | 23 → 26 | 1.130× [1.091, 1.261] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,438 → 9,422 | 0.998× [0.995, 1.000] | 9,906 → 9,922 | 1.002× [1.002, 1.003] | 6,859 |
| Intervallo wall della telemetria | ms | 1,803 → 1,821 | 1.006× [0.899, 1.028] | 3,152 → 3,186 | 1.011× [0.995, 1.016] | 1,017 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 14 |
| Operazioni completate (totale) | op/s | 244.182,54 → 244.751,58 | 0.995× [0.982, 1.014] | 153.379,52 → 153.929,04 | 0.997× [0.988, 1.028] | 321.945,15 |
| Letture completate | op/s | 244.182,54 → 244.751,58 | 0.995× [0.982, 1.014] | 153.379,52 → 153.929,04 | 0.997× [0.988, 1.028] | 321.945,15 |
| Lettura completata · frequenza di servizio | op/s | 125.460,71 → 125.651,97 | 0.993× [0.981, 1.009] | 78.262,57 → 78.516,25 | 0.993× [0.985, 1.019] | 171.237,97 |
| Preparazione | ms | 28,714 → 26,559 | 0.911× [0.894, 0.992] | 45,900 → 47,479 | 1.041× [0.737, 1.079] | 19,342 |
| Durata totale del carico | ms | 2,097 → 2,092 | 1.005× [0.986, 1.018] | 3,338 → 3,326 | 1.003× [0.973, 1.012] | 1,590 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,458 → 12,792 | 1.011× [0.998, 1.027] | 21,458 → 21,208 | 0.988× [0.978, 1.024] | 4,188 |
| Lettura completata · P95 | µs | 15,959 → 15,708 | 1.025× [0.937, 1.036] | 26,042 → 26,208 | 0.997× [0.973, 1.024] | 12,291 |
| Lettura completata · P99 | µs | 28,875 → 23,917 | 0.820× [0.818, 1.062] | 42,167 → 42,125 | 0.999× [0.865, 1.111] | 17,083 |
| Lettura completata · minimo dei campioni | µs | 0,917 → 0,958 | 1.045× [1.044, 1.046] | 0,875 → 0,958 | 1.047× [1.046, 1.095] | 2,250 |
| Lettura completata · massimo dei campioni | µs | 82,042 → 78,458 | 0.992× [0.949, 1.007] | 111,750 → 112,125 | 1.003× [0.975, 1.036] | 33,083 |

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
| Picco RSS | MiB | 9,688 → 9,672 | 0.998× [0.997, 1.005] | 10,297 → 10,234 | 0.994× [0.994, 0.995] | 7,031 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,9528 → 1,9675 | 0.976× [0.965, 1.014] | 2,0630 → 2,0558 | 0.992× [0.518, 1.917] | 1,9844 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8 → 5 | 0.571× [0.556, 1.625] | 5 → 4 | 0.800× [0.500, 1.000] | 129 |
| CPU di sistema | ms | 1,065 → 1,048 | 0.984× [0.950, 1.038] | 0,754 → 0,717 | 1.003× [0.871, 1.067] | 1,057 |
| CPU totale | ms | 4,190 → 4,191 | 1.001× [0.992, 1.019] | 6,665 → 6,645 | 1.007× [0.971, 1.014] | 2,958 |
| CPU utente | ms | 3,125 → 3,146 | 1.007× [1.006, 1.012] | 5,926 → 5,928 | 1.000× [0.984, 1.015] | 1,901 |
| Occupazione CPU del processo | % | 199,83 → 200,29 | 1.001× [0.996, 1.005] | 198,90 → 199,78 | 1.002× [0.998, 1.004] | 186,00 |
| RSS corrente a fine telemetria | MiB | 9,484 → 9,469 | 0.998× [0.997, 1.005] | 10,078 → 10,016 | 0.994× [0.994, 0.995] | 6,984 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,141 → 4,115 | 0.983× [0.981, 1.000] | 6,843 → 6,825 | 0.966× [0.520, 1.940] | 3,155 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 28 → 29 | 1.036× [0.931, 1.074] | 42 → 44 | 1.024× [1.023, 1.095] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,688 → 9,672 | 0.998× [0.997, 1.005] | 10,297 → 10,234 | 0.994× [0.994, 0.995] | 7,031 |
| Intervallo wall della telemetria | ms | 2,097 → 2,092 | 1.005× [0.986, 1.018] | 3,338 → 3,326 | 1.003× [0.973, 1.012] | 1,590 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 11,375 |
| Operazioni completate (totale) | op/s | 430.214,50 → 424.477,95 | 0.988× [0.982, 0.991] | 290.616,66 → 283.551,73 | 0.987× [0.916, 0.991] | 425.897,74 |
| Letture completate | op/s | 430.214,50 → 424.477,95 | 0.988× [0.982, 0.991] | 290.616,66 → 283.551,73 | 0.987× [0.916, 0.991] | 425.897,74 |
| Lettura completata · frequenza di servizio | op/s | 111.997,48 → 110.930,14 | 0.994× [0.981, 1.006] | 75.109,49 → 73.290,45 | 0.976× [0.942, 0.989] | 115.547,16 |
| Preparazione | ms | 26,736 → 26,907 | 1.029× [0.886, 1.042] | 42,491 → 43,130 | 1.023× [1.015, 1.092] | 17,396 |
| Durata totale del carico | ms | 2,380 → 2,412 | 1.013× [1.009, 1.018] | 3,524 → 3,611 | 1.013× [1.009, 1.091] | 2,404 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,583 → 13,666 | 1.006× [1.000, 1.019] | 21,812 → 22,041 | 1.010× [1.000, 1.025] | 6,771 |
| Lettura completata · P95 | µs | 18,375 → 18,500 | 1.007× [0.953, 1.011] | 26,500 → 27,417 | 1.035× [1.014, 1.101] | 19,792 |
| Lettura completata · P99 | µs | 30,083 → 32,375 | 1.061× [1.017, 1.101] | 62,084 → 58,917 | 0.938× [0.925, 1.074] | 25,625 |
| Lettura completata · minimo dei campioni | µs | 1 → 1,042 | 1.041× [1.001, 1.083] | 1 → 1,041 | 1.041× [0.958, 1.087] | 2,417 |
| Lettura completata · massimo dei campioni | µs | 95,083 → 83,625 | 0.876× [0.866, 1.005] | 124,250 → 122,625 | 0.993× [0.977, 1.068] | 42,375 |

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
| Picco RSS | MiB | 10,078 → 10,141 | 1.006× [1.003, 1.006] | 10,938 → 10,938 | 1.000× [0.999, 1.003] | 7,391 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8649 → 3,8174 | 0.995× [0.985, 1.010] | 4,0388 → 4,0313 | 1.006× [0.998, 1.153] | 3,4115 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 43 → 38 | 0.860× [0.826, 1.242] | 18 → 21 | 1.200× [1.105, 1.222] | 609 |
| CPU di sistema | ms | 2,488 → 2,532 | 0.997× [0.972, 1.018] | 1,543 → 1,649 | 1.069× [1.014, 1.138] | 3,359 |
| CPU totale | ms | 9,343 → 9,431 | 1.007× [0.995, 1.017] | 13,845 → 14,176 | 1.024× [1.011, 1.062] | 7,467 |
| CPU utente | ms | 6,867 → 6,911 | 1.011× [1.004, 1.017] | 12,302 → 12,527 | 1.018× [1.011, 1.052] | 4,165 |
| Occupazione CPU del processo | % | 392,53 → 391,44 | 0.998× [0.983, 0.999] | 392,93 → 389,61 | 1.002× [0.973, 1.010] | 317,36 |
| RSS corrente a fine telemetria | MiB | 9,656 → 9,719 | 1.006× [1.003, 1.006] | 10,500 → 10,500 | 1.000× [0.999, 1.003] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,187 → 9,241 | 1.005× [1.002, 1.022] | 14,376 → 14,661 | 1.020× [1.007, 1.259] | 8,020 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 50 → 56 | 1.094× [0.980, 1.120] | 84 → 87 | 1.048× [1.024, 1.060] | 21 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,078 → 10,141 | 1.006× [1.003, 1.006] | 10,938 → 10,938 | 1.000× [0.999, 1.003] | 7,391 |
| Intervallo wall della telemetria | ms | 2,380 → 2,412 | 1.013× [1.009, 1.018] | 3,524 → 3,611 | 1.013× [1.009, 1.091] | 2,404 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0 | — | 0 → 0 | — | 13,458 |
| Operazioni completate (totale) | op/s | 464.092,12 → 444.915,14 | 0.961× [0.959, 0.965] | 373.073,09 → 365.760,59 | 1.003× [0.971, 1.025] | 357.139,24 |
| Letture completate | op/s | 464.092,12 → 444.915,14 | 0.961× [0.959, 0.965] | 373.073,09 → 365.760,59 | 1.003× [0.971, 1.025] | 357.139,24 |
| Lettura completata · frequenza di servizio | op/s | 61.036,81 → 58.087,87 | 0.968× [0.952, 0.978] | 48.649,56 → 48.217,33 | 1.008× [0.974, 1.017] | 46.513,74 |
| Preparazione | ms | 26,671 → 26,445 | 0.992× [0.930, 1.029] | 42,781 → 42,326 | 0.989× [0.902, 1.357] | 19,360 |
| Durata totale del carico | ms | 4,413 → 4,603 | 1.041× [1.037, 1.043] | 5,490 → 5,599 | 0.997× [0.975, 1.030] | 5,734 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,042 → 18,666 | 1.047× [0.995, 1.062] | 24,667 → 24,875 | 1.010× [1.007, 1.014] | 15,438 |
| Lettura completata · P95 | µs | 39,167 → 40,250 | 1.028× [0.969, 1.046] | 48,583 → 47,875 | 0.974× [0.946, 1.045] | 61,500 |
| Lettura completata · P99 | µs | 57,625 → 60,667 | 1.056× [0.946, 1.071] | 92,667 → 85,958 | 0.928× [0.802, 0.973] | 86,917 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1 | 1.000× [0.884, 1.000] | 1,125 → 1,125 | 1.037× [1.000, 1.039] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 186,375 → 156,334 | 0.833× [0.809, 0.986] | 232 → 211,667 | 0.912× [0.837, 0.972] | 138,791 |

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
| Picco RSS | MiB | 11,031 → 11,047 | 1.001× [1.000, 1.004] | 12,469 → 12,438 | 0.999× [0.994, 1.001] | 8,297 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3631 → 4,2821 | 0.986× [0.961, 0.991] | 4,9763 → 4,9425 | 0.994× [0.985, 1.026] | 3,2319 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 747 → 816 | 1.092× [0.907, 1.129] | 510 → 509 | 1.031× [0.792, 1.047] | 1.817 |
| CPU di sistema | ms | 12,307 → 12,622 | 1.011× [0.993, 1.036] | 8,979 → 8,807 | 0.982× [0.964, 1.002] | 23,563 |
| CPU totale | ms | 31,317 → 33,068 | 1.049× [1.016, 1.058] | 40,947 → 41,207 | 1.010× [0.994, 1.025] | 35,492 |
| CPU utente | ms | 19,072 → 20,446 | 1.072× [1.032, 1.074] | 31,968 → 32,400 | 1.018× [1.002, 1.031] | 11,970 |
| Occupazione CPU del processo | % | 708,33 → 712,93 | 1.008× [0.980, 1.014] | 739,74 → 743,27 | 0.996× [0.995, 1.036] | 618,42 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,188 | 1.002× [1.000, 1.003] | 11,594 → 11,562 | 0.999× [0.993, 1.001] | 8,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 19,321 → 19,903 | 1.026× [0.996, 1.034] | 27,416 → 27,452 | 1.001× [0.992, 1.015] | 18,519 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 114 → 112 | 0.982× [0.957, 1.123] | 180 → 180 | 0.994× [0.984, 1.017] | 49 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,031 → 11,047 | 1.001× [1.000, 1.004] | 12,469 → 12,438 | 0.999× [0.994, 1.001] | 8,297 |
| Intervallo wall della telemetria | ms | 4,413 → 4,603 | 1.041× [1.037, 1.043] | 5,490 → 5,599 | 0.997× [0.975, 1.030] | 5,734 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,226 |
| Operazioni completate (totale) | op/s | 179,47 → 163,04 | 0.933× [0.908, 1.309] | 179,51 → 177,01 | 0.962× [0.897, 1.086] | 764,54 |
| Operazioni completate, checkpoint finale incluso | op/s | 179,47 → 163,04 | 0.933× [0.908, 1.309] | 179,51 → 177,01 | 0.962× [0.897, 1.086] | 736,27 |
| Scritture completate, checkpoint finale incluso | op/s | 89,74 → 81,52 | 0.933× [0.908, 1.309] | 89,75 → 88,51 | 0.962× [0.897, 1.086] | 368,13 |
| Letture completate | op/s | 89,74 → 81,52 | 0.933× [0.908, 1.309] | 89,75 → 88,51 | 0.962× [0.897, 1.086] | 382,27 |
| Lettura completata · frequenza di servizio | op/s | 52.816,17 → 65.395,14 | 1.238× [1.110, 1.238] | 36.002,26 → 36.068,16 | 1.002× [0.992, 1.018] | 156.831,99 |
| Preparazione | ms | 30,455 → 29,960 | 0.933× [0.931, 1.138] | 44,554 → 53,740 | 1.115× [1.062, 1.215] | 20,695 |
| Durata totale del carico | ms | 356,603 → 392,531 | 1.072× [0.764, 1.101] | 356,527 → 361,552 | 1.039× [0.921, 1.115] | 83,710 |
| Scritture completate | op/s | 89,74 → 81,52 | 0.933× [0.908, 1.309] | 89,75 → 88,51 | 0.962× [0.897, 1.086] | 382,27 |
| Scrittura completata · frequenza di servizio | op/s | 89,76 → 81,54 | 0.933× [0.908, 1.309] | 89,79 → 88,53 | 0.962× [0.897, 1.086] | 382,59 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 13,875 → 12,104 | 0.879× [0.869, 1.023] | 24,771 → 25,146 | 1.012× [0.992, 1.015] | 4,688 |
| Lettura completata · P95 | µs | 89,458 → 38,958 | 0.435× [0.406, 0.487] | 121,625 → 119,916 | 0.989× [0.960, 1.012] | 12,041 |
| Lettura completata · minimo dei campioni | µs | 1,167 → 1 | 0.906× [0.857, 0.958] | 1,125 → 1,208 | 1.035× [1.000, 1.154] | 4,333 |
| Lettura completata · massimo dei campioni | µs | 247,958 → 189,958 | 0.773× [0.766, 0.802] | 298,375 → 291,958 | 0.978× [0.973, 1.007] | 37,625 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,980 → 12,096 | 1.010× [0.814, 1.079] | 12,154 → 11,945 | 0.985× [0.983, 1.050] | 2,355 |
| Scrittura completata · P95 | ms | 13,922 → 12,949 | 0.927× [0.867, 0.944] | 13,087 → 13,018 | 1.005× [0.995, 1.027] | 4,058 |
| Scrittura completata · minimo dei campioni | ms | 5,571 → 11,044 | 1.991× [0.627, 2.296] | 6,086 → 5,331 | 0.870× [0.528, 1.966] | 1,180 |
| Scrittura completata · massimo dei campioni | ms | 13,951 → 12,956 | 1.000× [0.906, 1.000] | 14,018 → 15,926 | 1.132× [1.000, 1.385] | 7,652 |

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
| Picco RSS | MiB | 10,047 → 10,016 | 1.000× [0.997, 1.003] | 10,406 → 10,391 | 1.003× [0.998, 1.003] | 7 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0148 → 0,0118 | 0.940× [0.521, 1.690] | 0,0130 → 0,0130 | 0.936× [0.801, 1.058] | 0,0206 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 439 → 437 | 0.995× [0.984, 0.998] | 435 → 441 | 1.005× [0.993, 1.014] | 140 |
| CPU di sistema | ms | 31,480 → 21,765 | 0.631× [0.621, 1.488] | 29,501 → 31,912 | 1.082× [1.073, 1.233] | 4,249 |
| CPU totale | ms | 44,259 → 33,733 | 0.697× [0.652, 1.446] | 41,211 → 44,784 | 1.096× [1.087, 1.188] | 5,023 |
| CPU utente | ms | 12,779 → 11,968 | 0.861× [0.726, 1.351] | 12,365 → 13,928 | 1.100× [1.099, 1.151] | 0,774 |
| Occupazione CPU del processo | % | 12,45 → 10,62 | 0.853× [0.633, 1.350] | 10,85 → 12,91 | 1.066× [1.045, 1.190] | 6,81 |
| RSS corrente a fine telemetria | MiB | 9,875 → 9,844 | 1.000× [0.997, 1.003] | 10,234 → 10,219 | 1.003× [0.998, 1.003] | 6,953 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,970 → 11,782 | 0.933× [0.908, 1.309] | 12,972 → 12,792 | 0.962× [0.897, 1.086] | 5,273 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,247 → 4,712 | 1.035× [0.558, 1.291] | 4,835 → 4,821 | 0.975× [0.832, 1.043] | 1,728 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 57 → 56 | 0.967× [0.965, 1.037] | 57 → 59 | 1.082× [0.930, 1.135] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,047 → 10,016 | 1.000× [0.997, 1.003] | 10,406 → 10,391 | 1.003× [0.998, 1.003] | 7 |
| Intervallo wall della telemetria | ms | 356,603 → 392,531 | 1.072× [0.764, 1.101] | 356,527 → 361,552 | 1.039× [0.921, 1.115] | 83,710 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 1,416 |
| Operazioni completate (totale) | op/s | 390,78 → 418,29 | 1.100× [1.070, 1.119] | 431,62 → 399,41 | 1.006× [0.875, 1.017] | 1.635,72 |
| Operazioni completate, checkpoint finale incluso | op/s | 390,78 → 418,29 | 1.100× [1.070, 1.119] | 431,62 → 399,41 | 1.006× [0.875, 1.017] | 1.606,64 |
| Scritture completate, checkpoint finale incluso | op/s | 97,70 → 104,57 | 1.100× [1.070, 1.119] | 107,90 → 99,85 | 1.006× [0.875, 1.017] | 401,66 |
| Letture completate | op/s | 293,09 → 313,72 | 1.100× [1.070, 1.119] | 323,71 → 299,56 | 1.006× [0.875, 1.017] | 1.226,79 |
| Lettura completata · frequenza di servizio | op/s | 44.703,91 → 45.338,26 | 0.953× [0.904, 1.190] | 38.081,31 → 32.937,32 | 0.994× [0.854, 1.177] | 93.263,92 |
| Preparazione | ms | 30,755 → 28,637 | 0.992× [0.920, 1.062] | 44,121 → 46,254 | 1.018× [0.951, 1.048] | 17,984 |
| Durata totale del carico | ms | 327,548 → 306,005 | 0.909× [0.894, 0.934] | 296,558 → 320,473 | 0.995× [0.983, 1.143] | 78,253 |
| Scritture completate | op/s | 97,70 → 104,57 | 1.100× [1.070, 1.119] | 107,90 → 99,85 | 1.006× [0.875, 1.017] | 408,93 |
| Scrittura completata · frequenza di servizio | op/s | 97,72 → 104,61 | 1.100× [1.070, 1.119] | 107,94 → 99,87 | 1.005× [0.875, 1.017] | 409,29 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 18,666 → 13,292 | 0.824× [0.706, 1.007] | 22,270 → 25,542 | 0.988× [0.855, 1.169] | 6,646 |
| Lettura completata · P95 | µs | 99,208 → 100,500 | 1.021× [0.885, 1.132] | 118,334 → 134,583 | 1.113× [0.865, 1.229] | 29 |
| Lettura completata · minimo dei campioni | µs | 1,375 → 1,083 | 0.852× [0.788, 1.031] | 1,041 → 1,166 | 1.044× [0.875, 1.201] | 2,667 |
| Lettura completata · massimo dei campioni | µs | 284,125 → 302,958 | 1.039× [0.953, 1.158] | 302,500 → 339,667 | 1.126× [0.833, 1.164] | 43,083 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,262 → 10,442 | 0.927× [0.908, 0.956] | 10,966 → 10,451 | 0.992× [0.953, 1.183] | 1,362 |
| Scrittura completata · P95 | ms | 12,924 → 12,053 | 0.931× [0.923, 1.000] | 12,022 → 12,063 | 1.004× [1.001, 1.093] | 4,024 |
| Scrittura completata · minimo dei campioni | ms | 4,339 → 5,006 | 1.042× [0.914, 1.154] | 4,940 → 4,057 | 1.007× [0.821, 1.010] | 1,203 |
| Scrittura completata · massimo dei campioni | ms | 12,953 → 12,933 | 0.928× [0.753, 0.999] | 12,035 → 17,864 | 1.377× [1.173, 1.496] | 8,254 |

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
| Picco RSS | MiB | 10,156 → 10,172 | 1.002× [0.998, 1.011] | 10,828 → 10,766 | 0.996× [0.994, 0.996] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0150 → 0,0278 | 1.797× [1.285, 3.024] | 0,0215 → 0,0210 | 1.108× [0.910, 1.767] | 0,0361 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 451 → 446 | 1.014× [0.976, 1.035] | 451 → 438 | 0.971× [0.958, 1.011] | 183 |
| CPU di sistema | ms | 21,560 → 17,186 | 0.815× [0.607, 0.895] | 20,230 → 19,296 | 0.875× [0.638, 1.028] | 3,899 |
| CPU totale | ms | 34,200 → 27,327 | 0.810× [0.605, 0.892] | 32,411 → 31,296 | 0.894× [0.664, 1.040] | 4,899 |
| CPU utente | ms | 12,662 → 10,141 | 0.801× [0.601, 0.886] | 12,181 → 12 | 0.926× [0.705, 1.060] | 1 |
| Occupazione CPU del processo | % | 10,44 → 9,47 | 0.891× [0.677, 0.954] | 10,44 → 8,66 | 0.899× [0.581, 1.058] | 6,26 |
| RSS corrente a fine telemetria | MiB | 9,953 → 9,969 | 1.002× [0.998, 1.014] | 10,625 → 10,547 | 0.994× [0.982, 0.996] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 14,120 → 15,114 | 1.100× [1.070, 1.119] | 15,596 → 14,432 | 1.006× [0.875, 1.017] | 5,641 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,915 → 8,025 | 1.633× [1.200, 2.703] | 6,670 → 7,352 | 1.102× [0.895, 2.019] | 3,042 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 78 → 78 | 1.000× [0.910, 1.182] | 95 → 88 | 0.938× [0.853, 0.978] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,156 → 10,172 | 1.002× [0.998, 1.011] | 10,828 → 10,766 | 0.996× [0.994, 0.996] | 7,250 |
| Intervallo wall della telemetria | ms | 327,548 → 306,005 | 0.909× [0.894, 0.934] | 296,558 → 320,473 | 0.995× [0.983, 1.143] | 78,253 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 3,132 |
| Operazioni completate (totale) | op/s | 724,09 → 689,16 | 0.944× [0.899, 1.025] | 685,25 → 756,34 | 1.030× [1.023, 1.151] | 2.671,51 |
| Operazioni completate, checkpoint finale incluso | op/s | 724,09 → 689,16 | 0.944× [0.899, 1.025] | 685,25 → 756,34 | 1.030× [1.023, 1.151] | 2.586,95 |
| Scritture completate, checkpoint finale incluso | op/s | 90,51 → 86,14 | 0.944× [0.899, 1.025] | 85,66 → 94,54 | 1.030× [1.023, 1.151] | 323,37 |
| Letture completate | op/s | 633,58 → 603,01 | 0.944× [0.899, 1.025] | 599,59 → 661,80 | 1.030× [1.023, 1.151] | 2.337,57 |
| Lettura completata · frequenza di servizio | op/s | 29.482,62 → 28.665,74 | 0.972× [0.931, 0.978] | 21.806,23 → 22.722,85 | 1.004× [0.988, 1.135] | 42.095,66 |
| Preparazione | ms | 28,021 → 29,433 | 1.047× [0.993, 1.325] | 46,203 → 46,100 | 0.978× [0.958, 1.009] | 20,069 |
| Durata totale del carico | ms | 353,547 → 371,467 | 1.059× [0.976, 1.112] | 373,586 → 338,473 | 0.971× [0.869, 0.978] | 95,826 |
| Scritture completate | op/s | 90,51 → 86,14 | 0.944× [0.899, 1.025] | 85,66 → 94,54 | 1.030× [1.023, 1.151] | 333,94 |
| Scrittura completata · frequenza di servizio | op/s | 90,53 → 86,17 | 0.944× [0.899, 1.024] | 85,69 → 94,58 | 1.030× [1.023, 1.151] | 334,22 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 19,688 → 20,479 | 1.013× [1.009, 1.290] | 30,042 → 29,188 | 0.972× [0.944, 1.040] | 15,271 |
| Lettura completata · P95 | µs | 105,209 → 111,292 | 1.058× [0.965, 1.375] | 194,833 → 198,708 | 1.007× [0.896, 1.034] | 64,125 |
| Lettura completata · P99 | µs | 361,541 → 395,833 | 0.946× [0.804, 1.150] | 432,917 → 478,666 | 0.986× [0.942, 1.106] | 138,667 |
| Lettura completata · minimo dei campioni | µs | 1,125 → 1,250 | 1.262× [1.111, 1.778] | 1,083 → 1,166 | 1.041× [0.699, 1.462] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 478,291 → 407,583 | 0.746× [0.692, 1.235] | 528,708 → 502,125 | 0.910× [0.816, 0.950] | 186,625 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,028 → 11,933 | 1.082× [0.973, 1.094] | 11,920 → 11,974 | 0.985× [0.929, 1.018] | 3,081 |
| Scrittura completata · P95 | ms | 12,011 → 12,963 | 1.081× [0.935, 1.082] | 13,003 → 12,985 | 1.001× [0.997, 1.001] | 4,046 |
| Scrittura completata · minimo dei campioni | ms | 9,941 → 9,862 | 0.992× [0.990, 0.994] | 10,029 → 4,476 | 0.837× [0.380, 0.924] | 1,214 |
| Scrittura completata · massimo dei campioni | ms | 12,383 → 13,015 | 1.051× [0.921, 1.081] | 13,214 → 16,795 | 1.295× [0.985, 1.470] | 5,819 |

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
| Picco RSS | MiB | 10,797 → 10,828 | 1.006× [0.999, 1.007] | 12,031 → 11,984 | 0.996× [0.987, 1.009] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 1,175 | 1.000× [1.000, 1.000] | 0,943 → 0,943 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0227 → 0,0222 | 0.981× [0.594, 1.110] | 0,0230 → 0,0267 | 1.071× [0.905, 1.160] | 0,0561 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 562 → 585 | 1.027× [1.009, 1.041] | 544 → 542 | 1.009× [0.996, 1.020] | 340 |
| CPU di sistema | ms | 22,921 → 23,809 | 1.039× [0.934, 1.259] | 24,177 → 22,132 | 0.987× [0.877, 1.055] | 6,755 |
| CPU totale | ms | 36,635 → 38,266 | 1.045× [0.938, 1.258] | 41,006 → 37,121 | 0.980× [0.896, 1.056] | 8,932 |
| CPU utente | ms | 13,714 → 14,457 | 1.054× [0.944, 1.257] | 16,829 → 15,539 | 0.969× [0.923, 1.057] | 2,167 |
| Occupazione CPU del processo | % | 10,05 → 10,22 | 0.986× [0.961, 1.131] | 10,58 → 10,86 | 1.002× [0.923, 1.215] | 8,69 |
| RSS corrente a fine telemetria | MiB | 10,250 → 10,250 | 0.998× [0.997, 1.003] | 11,469 → 11,391 | 0.993× [0.984, 1.015] | 7,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 4,625 → 4,625 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 13,082 → 12,451 | 0.944× [0.899, 1.025] | 12,380 → 13,664 | 1.030× [1.023, 1.151] | 4,606 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 8,013 → 8,325 | 1.039× [0.661, 1.084] | 8,014 → 9,033 | 1.047× [0.786, 1.127] | 5,055 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 118 → 120 | 1.017× [0.943, 1.069] | 175 → 173 | 0.935× [0.931, 1.119] | 19 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,797 → 10,828 | 1.006× [0.999, 1.007] | 12,031 → 11,984 | 0.996× [0.987, 1.009] | 7,750 |
| Intervallo wall della telemetria | ms | 353,547 → 371,467 | 1.059× [0.976, 1.112] | 373,586 → 338,473 | 0.971× [0.869, 0.978] | 95,826 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 4,081 |
| Operazioni completate (totale) | op/s | 181,50 → 190,49 | 1.050× [1.032, 1.088] | 184,35 → 186,58 | 1.040× [0.925, 1.058] | 533,70 |
| Operazioni completate, checkpoint finale incluso | op/s | 181,50 → 190,49 | 1.050× [1.032, 1.088] | 184,35 → 186,58 | 1.040× [0.925, 1.058] | 529,20 |
| Scritture completate, checkpoint finale incluso | op/s | 90,75 → 95,24 | 1.050× [1.032, 1.088] | 92,17 → 93,29 | 1.040× [0.925, 1.058] | 264,60 |
| Letture completate | op/s | 90,75 → 95,24 | 1.050× [1.032, 1.088] | 92,17 → 93,29 | 1.040× [0.925, 1.058] | 266,85 |
| Lettura completata · frequenza di servizio | op/s | 80.315,79 → 110.420,60 | 1.217× [1.161, 1.410] | 49.830,61 → 54.181,94 | 1.085× [1.021, 1.182] | 207.134,49 |
| Preparazione | ms | 23,866 → 23,088 | 0.944× [0.896, 1.059] | 34,648 → 34,374 | 0.986× [0.908, 1.041] | 14,697 |
| Durata totale del carico | s | 1,410 → 1,344 | 0.953× [0.919, 0.969] | 1,389 → 1,372 | 0.961× [0.945, 1.081] | 0,480 |
| Scritture completate | op/s | 90,75 → 95,24 | 1.050× [1.032, 1.088] | 92,17 → 93,29 | 1.040× [0.925, 1.058] | 266,85 |
| Scrittura completata · frequenza di servizio | op/s | 90,75 → 95,25 | 1.050× [1.032, 1.088] | 92,18 → 93,29 | 1.040× [0.925, 1.058] | 266,90 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,292 → 11,562 | 0.939× [0.770, 0.965] | 29,042 → 20,166 | 0.810× [0.689, 0.966] | 4,292 |
| Lettura completata · P95 | µs | 20,417 → 16,209 | 0.684× [0.594, 1.078] | 35,792 → 37,667 | 1.088× [0.966, 1.172] | 6,875 |
| Lettura completata · P99 | µs | 114,042 → 80,667 | 0.642× [0.344, 1.134] | 148,250 → 109,375 | 0.750× [0.725, 1.011] | 11,583 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 0,916 | 0.733× [0.700, 1.148] | 1,208 → 1,333 | 1.035× [1.032, 1.268] | 4,084 |
| Lettura completata · massimo dei campioni | µs | 302,583 → 198,250 | 0.773× [0.628, 0.849] | 365,583 → 321,708 | 0.880× [0.809, 0.992] | 36,208 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,872 → 11,054 | 0.987× [0.931, 0.992] | 11,118 → 11,111 | 0.997× [0.994, 1.076] | 3,946 |
| Scrittura completata · P95 | ms | 12,994 → 12,931 | 0.990× [0.928, 0.995] | 12,123 → 12,915 | 1.001× [1.000, 1.065] | 4,032 |
| Scrittura completata · P99 | ms | 13,153 → 13,002 | 0.993× [0.767, 1.140] | 12,960 → 12,969 | 1.005× [0.933, 1.050] | 5,002 |
| Scrittura completata · minimo dei campioni | ms | 3,999 → 3,878 | 0.978× [0.966, 1.091] | 3,892 → 4,034 | 1.074× [1.037, 2.523] | 1,548 |
| Scrittura completata · massimo dei campioni | ms | 20,124 → 18,090 | 0.875× [0.645, 1.134] | 18,129 → 13,044 | 0.719× [0.691, 0.872] | 8,610 |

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
| Spazio allocato dal filesystem | MiB | 12,797 → 12,797 | 1.000× [0.952, 1.029] | 13,109 → 13,016 | 0.974× [0.974, 1.019] | 0,020 |
| File principale | MiB | 12,266 → 12,266 | 1.000× [1.000, 1.000] | 12,484 → 12,484 | 1.000× [1.000, 1.000] | 0,020 |
| Picco RSS | MiB | 8,812 → 8,781 | 0.998× [0.993, 1.000] | 9,125 → 9,125 | 1.000× [0.997, 1.000] | 6,828 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,508 | 1.000× [1.000, 1.000] | 1,482 → 1,482 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0102 → 0,0159 | 0.984× [0.878, 1.733] | 0,0133 → 0,0141 | 1.056× [0.818, 1.521] | 0,0102 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.761 → 1.741 | 0.995× [0.988, 0.999] | 1.738 → 1.761 | 1.010× [0.990, 1.020] | 567 |
| CPU di sistema | ms | 89,778 → 77,660 | 0.946× [0.865, 1.025] | 81,383 → 83,282 | 1.023× [0.932, 1.058] | 27,071 |
| CPU totale | ms | 139,436 → 121,835 | 0.957× [0.874, 1.023] | 128,275 → 129,517 | 1.010× [0.915, 1.052] | 30,273 |
| CPU utente | ms | 49,658 → 44,175 | 0.976× [0.890, 1.018] | 46,892 → 46,235 | 0.986× [0.884, 1.042] | 3,177 |
| Occupazione CPU del processo | % | 9,89 → 9,10 | 1.041× [0.917, 1.055] | 9,51 → 9,33 | 0.974× [0.952, 1.069] | 6,31 |
| RSS corrente a fine telemetria | MiB | 8,641 → 8,609 | 0.998× [0.993, 1.000] | 8,953 → 8,953 | 1.000× [0.997, 1.000] | 6,781 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 18,500 → 18,500 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 13,116 → 13,766 | 1.050× [1.032, 1.088] | 13,322 → 13,483 | 1.040× [0.925, 1.058] | 3,656 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,560 → 21,099 | 0.905× [0.851, 1.651] | 17,980 → 17,931 | 0.997× [0.884, 1.462] | 5,106 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 62 → 64 | 1.000× [1.000, 1.082] | 66 → 62 | 0.939× [0.758, 0.985] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,812 → 8,781 | 0.998× [0.993, 1.000] | 9,125 → 9,125 | 1.000× [0.997, 1.000] | 6,828 |
| Intervallo wall della telemetria | s | 1,410 → 1,344 | 0.953× [0.919, 0.969] | 1,389 → 1,372 | 0.961× [0.945, 1.081] | 0,480 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 13,580 → 11,642 | 0.930× [0.857, 1.845] | 12,170 → 12,708 | 1.082× [0.851, 1.103] | 8,398 |
| Commit | ms | 13,580 → 11,642 | 0.930× [0.857, 1.845] | 12,170 → 12,708 | 1.082× [0.851, 1.103] | 4,393 |
| Caricamento con tutte le fasi previste | ms | 15,129 → 14,181 | 0.936× [0.868, 1.603] | 26,286 → 27,204 | 1.035× [0.858, 1.081] | 8,915 |
| Righe, tutte le fasi previste | righe/s | 66.099,9 → 70.517,1 | 1.068× [0.624, 1.152] | 38.043,1 → 36.759,0 | 0.966× [0.925, 1.165] | 112.165,3 |
| Consolidamento | ms | — | — | 12,054 → 12,037 | 0.999× [0.842, 1.087] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 424.088,21 → 400.032,00 | 0.961× [0.943, 1.233] | 412.371,13 → 412.405,15 | 0.966× [0.905, 1.018] | 263.171,75 |
| Caricamento durevole | ms | 15,129 → 14,181 | 0.936× [0.868, 1.603] | 14,232 → 14,218 | 1.066× [0.872, 1.075] | 8,915 |
| Righe durevoli | righe/s | 66.099,9 → 70.517,1 | 1.068× [0.624, 1.152] | 70.263,2 → 70.333,6 | 0.938× [0.931, 1.146] | 112.165,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 45.027,60 → 46.856,40 | 0.912× [0.723, 1.090] | 46.242,77 → 46.728,54 | 1.011× [0.836, 1.096] | 53.190,92 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 338.020,55 → 324.338,35 | 0.960× [0.773, 1.154] | 355.012,78 → 348.869,66 | 0.961× [0.676, 1.154] | 28.818,61 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 188.380,68 → 192.300,30 | 1.053× [0.567, 1.072] | 198.672,87 → 165.289,26 | 0.828× [0.799, 0.982] | 7.524,00 |
| Caricamento SQL | ms | 1,548 → 1,494 | 0.995× [0.965, 1.063] | 1,486 → 1,528 | 1.016× [0.845, 1.078] | 0,515 |
| Righe caricate | righe/s | 645.873,0 → 669.549,3 | 1.005× [0.941, 1.037] | 673.060,7 → 654.378,7 | 0.984× [0.928, 1.184] | 1.941.276,4 |
| Apertura e DDL | ms | 20,301 → 21,567 | 1.062× [1.050, 1.370] | 20,322 → 21,609 | 1.025× [1.019, 1.094] | 8,868 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 476.190,48 → 508.491,81 | 0.924× [0.771, 1.323] | 504.235,58 → 377.301,54 | 0.748× [0.580, 0.806] | 226.408,26 |
| Riapertura | µs | 227,875 → 225,334 | 0.980× [0.951, 0.996] | 226,041 → 259,292 | 1.020× [0.827, 1.149] | 678,458 |
| Transazione con rollback | µs | 33,583 → 34,208 | 1.028× [1.019, 1.156] | 32,500 → 37,500 | 1.114× [1.110, 1.154] | 13,500 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 96.465,50 → 89.819,82 | 0.931× [0.693, 0.994] | 93.456,20 → 87.464,58 | 0.898× [0.719, 0.994] | 32.025,42 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 69,750 → 67,833 | 1.004× [0.935, 1.050] | 66,084 → 76,250 | 1.154× [0.678, 1.257] | 14,125 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1 → 1,083 | 0.999× [0.958, 1.130] | 1,167 → 1 | 1.043× [0.857, 1.064] | 3,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,916 → 0,958 | 1.046× [1.000, 1.111] | 0,917 → 0,875 | 0.954× [0.952, 1.159] | 3,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,750 → 8,083 | 1.043× [1.004, 1.069] | 7,791 → 7,958 | 1.038× [1.011, 1.070] | 5 |
| Equi-JOIN · prima chiamata | µs | 72,875 → 74,333 | 1.020× [1.012, 1.231] | 73,625 → 75,291 | 1.047× [1.023, 1.063] | 37,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 21,875 → 19,375 | 0.991× [0.836, 2.055] | 21,334 → 19,666 | 1.043× [0.922, 1.101] | 16,917 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,750 → 14,459 | 1.052× [1.034, 1.363] | 13,958 → 13,750 | 0.985× [0.976, 1.248] | 15,042 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,500 → 36,333 | 1.251× [0.905, 1.290] | 33 → 38,084 | 1.154× [0.895, 1.193] | 24,625 |
| SUM filtrata · prima chiamata | µs | 107,666 → 112,917 | 1.082× [0.998, 1.275] | 127,833 → 139,208 | 1.086× [0.970, 1.106] | 45,708 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,750 | 1.050× [1.000, 1.303] | 1,834 → 1,875 | 1.125× [0.848, 1.273] | 34,208 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 → 1,583 | 1.027× [0.973, 1.317] | 1,583 → 1,666 | 1.052× [1.027, 1.214] | 33,791 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,125 → 7,208 | 1.031× [0.759, 1.263] | 6,667 → 7,708 | 0.994× [0.958, 1.713] | 35,917 |
| GROUP BY COUNT · prima chiamata | µs | 199,667 → 206,417 | 1.044× [1.034, 1.431] | 223,750 → 228,333 | 1.022× [1.020, 1.201] | 155,209 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,458 → 5,459 | 1.032× [0.976, 3.052] | 3,375 → 4,583 | 1.358× [0.972, 1.769] | 131,333 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,834 → 3,125 | 1.103× [1.014, 1.547] | 2,792 → 3,250 | 1.164× [0.970, 1.182] | 128,375 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 11,208 → 11,708 | 1.003× [0.777, 1.045] | 12,084 → 13,625 | 1.128× [1.115, 1.297] | 138,541 |
| Ricerca puntuale · prima chiamata | µs | 44,083 → 42 | 1.004× [0.905, 1.081] | 69,667 → 81,917 | 1.081× [1.051, 1.176] | 9,250 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,375 → 1,292 | 1.107× [0.828, 1.273] | 1,291 → 1,417 | 1.098× [1.034, 1.364] | 4,334 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,167 → 1,083 | 1.000× [0.892, 1.290] | 1,125 → 1,167 | 1.078× [1.000, 1.156] | 4,042 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,916 → 4,792 | 1.095× [0.667, 1.331] | 4,917 → 6,875 | 1.375× [1.178, 1.465] | 5,292 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 63,416 → 61,416 | 0.968× [0.821, 1.291] | 111,375 → 101,833 | 1.050× [0.914, 1.298] | 38,750 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,750 → 9,250 | 1.018× [0.910, 1.529] | 8,833 → 11,750 | 1.330× [1.079, 1.796] | 32,584 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,541 → 8,375 | 1.036× [0.956, 1.354] | 8,416 → 8,625 | 1.078× [1.010, 1.356] | 26,084 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 13,791 → 17,291 | 1.185× [1.139, 1.277] | 14,375 → 15,583 | 1.210× [0.862, 1.229] | 36,417 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 7,922 → 7,922 | 1.000× [0.994, 1.002] | 7,969 → 7,938 | 0.996× [0.994, 1.004] | 6,609 |
| Picco RSS, consolidamento | MiB | — | — | 8,172 → 8,172 | 1.000× [1.000, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 7,406 → 7,312 | 0.989× [0.987, 0.994] | 7,422 → 7,344 | 0.989× [0.987, 0.994] | 6,609 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 544 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 557,06 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,547 → 6,531 | 0.998× [0.995, 0.998] | 6,562 → 6,516 | 0.993× [0.993, 0.998] | 6,516 |
| Picco RSS | MiB | 8,781 → 8,859 | 1.009× [1.007, 1.009] | 9,094 → 9,141 | 1.005× [0.995, 1.010] | 6,859 |
| Picco RSS, riapertura | MiB | 8,781 → 8,859 | 1.007× [1.007, 1.009] | 9,094 → 9,141 | 1.005× [0.995, 1.010] | 6,859 |
| Picco RSS, transazione con rollback | MiB | 8,750 → 8,828 | 1.009× [1.005, 1.009] | 9,078 → 9,125 | 1.005× [1.005, 1.012] | 6,828 |
| RSS corrente | MiB | 8,781 → 8,859 | 1.009× [1.007, 1.009] | 9,094 → 9,141 | 1.005× [0.995, 1.010] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,475 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,139 | 1.000× [1.000, 1.000] | 34,816 → 34,816 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2574 → 0,2556 | 0.993× [0.247, 1.051] | 0,2280 → 0,2197 | 1.083× [0.917, 1.454] | 0,5145 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 34 | 1.000× [0.944, 1.029] | 50 → 49 | 1.020× [0.920, 1.043] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.539 → 5.451 | 0.995× [0.984, 1.011] | 6.981 → 7.292 | 1.037× [0.885, 1.045] | 4.849 |
| CPU di sistema | ms | 3,689 → 3,637 | 0.986× [0.951, 1.013] | 4,602 → 4,810 | 1.023× [0.850, 1.046] | 2,470 |
| CPU totale | ms | 5,539 → 5,451 | 0.995× [0.984, 1.011] | 6,981 → 7,292 | 1.037× [0.885, 1.045] | 4,849 |
| CPU utente | ms | 1,850 → 1,834 | 1.007× [0.981, 1.180] | 2,381 → 2,482 | 1.042× [0.956, 1.063] | 2,379 |
| Occupazione CPU del processo | % | 15,11 → 15,17 | 1.004× [0.699, 1.008] | 14,90 → 15,85 | 0.961× [0.861, 1.116] | 23,45 |
| RSS corrente a fine telemetria | MiB | 8,781 → 8,859 | 1.009× [1.007, 1.009] | 9,094 → 9,141 | 1.005× [0.995, 1.010] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 472 | 1.000× [1.000, 1.000] | 816 → 816 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 12,576 → 12,500 | 0.997× [0.703, 1.020] | 16,326 → 15,718 | 0.973× [0.920, 1.076] | 6,974 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,467 → 9,427 | 0.996× [0.351, 1.030] | 11,128 → 11,186 | 1.006× [0.997, 1.494] | 10,375 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.467,05 → 9.426,84 | 0.996× [0.351, 1.030] | 11.128,24 → 11.185,56 | 1.006× [0.997, 1.494] | 10.374,99 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 218 → 225 | 1.032× [1.028, 1.032] | 238 → 243 | 1.021× [0.996, 1.035] | 100 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,781 → 8,859 | 1.009× [1.007, 1.009] | 9,094 → 9,141 | 1.005× [0.995, 1.010] | 6,859 |
| Intervallo wall della telemetria | ms | 36,652 → 36,876 | 1.003× [0.980, 1.423] | 48,812 → 50,699 | 1.028× [0.929, 1.087] | 20,164 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 15,816 → 15,697 | 0.996× [0.940, 1.067] | 14,732 → 15,811 | 1.073× [0.941, 1.078] | 8,251 |
| Commit | ms | 15,816 → 15,697 | 0.996× [0.940, 1.067] | 14,732 → 15,811 | 1.073× [0.941, 1.078] | 3,238 |
| Caricamento con tutte le fasi previste | ms | 19,317 → 19,318 | 1.001× [0.952, 1.058] | 35,421 → 35,405 | 1.028× [0.973, 1.028] | 12,998 |
| Righe, tutte le fasi previste | righe/s | 517.686,6 → 517.644,1 | 0.999× [0.945, 1.050] | 282.321,4 → 282.447,0 | 0.973× [0.972, 1.028] | 769.344,2 |
| Consolidamento | ms | — | — | 17,073 → 16,969 | 0.995× [0.994, 1.002] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 413.873,02 → 433.200,49 | 1.071× [1.010, 1.238] | 394.726,45 → 402.673,75 | 1.042× [1.020, 1.055] | 217.410,21 |
| Caricamento durevole | ms | 19,317 → 19,318 | 1.001× [0.952, 1.058] | 18,322 → 19,291 | 1.053× [0.955, 1.056] | 12,998 |
| Righe durevoli | righe/s | 517.686,6 → 517.644,1 | 0.999× [0.945, 1.050] | 545.794,4 → 518.383,1 | 0.950× [0.947, 1.048] | 769.344,2 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 44.543,03 → 47.449,58 | 1.059× [1.045, 1.065] | 48.192,77 → 49.484,37 | 0.996× [0.989, 1.034] | 57.333,53 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 366.999,41 → 349.870,55 | 0.970× [0.901, 0.977] | 360.360,36 → 349.846,07 | 1.015× [0.858, 1.055] | 3.341,04 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 206.560,36 → 172.425,68 | 0.908× [0.835, 1.039] | 210.899,27 → 189.279,22 | 0.935× [0.897, 1.000] | 778,29 |
| Caricamento SQL | ms | 3,532 → 3,608 | 1.022× [1.010, 1.022] | 3,580 → 3,480 | 0.969× [0.967, 1.014] | 4,710 |
| Righe caricate | righe/s | 2.831.657,9 → 2.771.458,9 | 0.979× [0.978, 0.990] | 2.793.458,4 → 2.873.493,9 | 1.032× [0.986, 1.034] | 2.122.916,9 |
| Apertura e DDL | ms | 20,836 → 20,862 | 1.028× [1.001, 1.045] | 21,657 → 21,469 | 0.980× [0.972, 1.056] | 9,642 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 500.000 → 366.972,48 | 0.825× [0.639, 0.872] | 428.595,92 → 389.590,15 | 0.909× [0.777, 1.257] | 227.293,39 |
| Riapertura | µs | 227,167 → 233,917 | 1.060× [0.969, 1.078] | 227,125 → 233,250 | 0.982× [0.968, 1.114] | 717,333 |
| Transazione con rollback | µs | 35,292 → 36,250 | 1.031× [0.896, 1.078] | 35,500 → 36,667 | 1.033× [1.008, 1.037] | 30,250 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 90.293,45 → 89.151,99 | 0.998× [0.939, 1.192] | 91.600,26 → 82.699,31 | 0.903× [0.885, 0.996] | 32.751,23 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 68,958 → 68,292 | 1.055× [0.962, 1.087] | 71,084 → 72,333 | 1.040× [0.994, 1.213] | 15,792 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,125 → 0,959 | 0.852× [0.742, 0.961] | 1,084 → 1 | 0.923× [0.857, 1.040] | 4,291 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,958 → 0,875 | 0.841× [0.826, 1.000] | 1 → 0,917 | 0.917× [0.916, 1.048] | 4,042 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,791 → 7,542 | 0.963× [0.935, 1.000] | 8,209 → 8,125 | 0.955× [0.944, 1.005] | 5,834 |
| Equi-JOIN · prima chiamata | µs | 69,625 → 70,500 | 1.003× [0.996, 1.013] | 71,958 → 68,541 | 0.953× [0.900, 1.078] | 44,500 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 20,959 → 17,917 | 0.803× [0.726, 0.977] | 18,833 → 17,500 | 0.886× [0.863, 0.966] | 16,500 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,708 → 15,083 | 1.107× [1.012, 1.151] | 13,584 → 14 | 1.018× [1.006, 1.047] | 14,584 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 36,625 → 34 | 0.928× [0.913, 1.030] | 32,375 → 31,166 | 0.975× [0.876, 1.104] | 21,917 |
| SUM filtrata · prima chiamata | µs | 696,708 → 704,875 | 1.003× [0.998, 1.012] | 805,333 → 814,292 | 1.011× [0.990, 1.034] | 311,958 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,666 → 1,666 | 1.025× [0.975, 1.076] | 1,750 → 1,750 | 1.000× [0.913, 1.024] | 299,666 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,458 → 1,541 | 1.091× [1.027, 1.143] | 1,584 → 1,583 | 0.999× [0.973, 1.056] | 297,375 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7 → 7,542 | 1.028× [0.958, 1.207] | 6,792 → 7,416 | 1.141× [0.988, 1.294] | 301,208 |
| GROUP BY COUNT · prima chiamata | ms | 1,576 → 1,580 | 0.999× [0.998, 1.021] | 1,696 → 1,668 | 0.993× [0.969, 1.007] | 1,370 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 0.972× [0.944, 1.316] | 0,003 → 0,004 | 1.141× [1.097, 1.352] | 1,282 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.067× [1.031, 1.254] | 0,003 → 0,003 | 1.125× [1.015, 1.127] | 1,271 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,009 | 1.015× [0.925, 1.232] | 0,010 → 0,010 | 0.870× [0.856, 0.924] | 1,294 |
| Ricerca puntuale · prima chiamata | µs | 41,834 → 41,709 | 1.000× [0.974, 1.067] | 73,209 → 71,750 | 0.962× [0.924, 1.085] | 9,250 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,250 → 1,375 | 1.137× [1.066, 1.194] | 1,334 → 1,292 | 0.940× [0.906, 1.200] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,167 → 1,167 | 1.035× [0.999, 1.037] | 1,166 → 1,166 | 0.964× [0.963, 1.001] | 4,041 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,792 → 6,750 | 1.175× [0.939, 1.446] | 6,625 → 7,625 | 1.034× [0.767, 1.625] | 5,208 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 65,083 → 61,042 | 0.919× [0.818, 1.261] | 95,625 → 101,458 | 1.013× [0.970, 1.078] | 37,042 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 11,916 → 9,792 | 0.773× [0.730, 0.851] | 8,875 → 11,542 | 1.065× [1.043, 1.371] | 29,417 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,500 → 8,542 | 1.000× [0.976, 1.055] | 8,583 → 8,834 | 1.043× [1.005, 1.076] | 27,583 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 14,458 → 15,708 | 1.164× [0.843, 1.427] | 14,875 → 15,750 | 1.070× [1.059, 1.146] | 36,375 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,203 → 9,203 | 0.998× [0.998, 1.002] | 9,219 → 9,219 | 1.000× [1.000, 1.005] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 9,484 → 9,500 | 1.002× [0.998, 1.007] | — |
| Picco RSS, caricamento sql | MiB | 7,484 → 7,422 | 0.992× [0.990, 0.996] | 7,484 → 7,438 | 0.994× [0.992, 0.994] | 6,766 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,953 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 204,80 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,547 → 6,547 | 1.000× [0.998, 1.000] | 6,562 → 6,531 | 0.995× [0.995, 0.998] | 6,516 |
| Picco RSS | MiB | 10,078 → 10,141 | 1.006× [1.005, 1.011] | 10,344 → 10,500 | 1.018× [1.011, 1.021] | 7,312 |
| Picco RSS, riapertura | MiB | 10,062 → 10,141 | 1.006× [1.006, 1.011] | 10,312 → 10,500 | 1.018× [1.014, 1.021] | 7,219 |
| Picco RSS, transazione con rollback | MiB | 10,047 → 10,125 | 1.008× [1.006, 1.012] | 10,281 → 10,484 | 1.017× [1.015, 1.021] | 7,203 |
| RSS corrente | MiB | 10,078 → 10,141 | 1.006× [1.005, 1.011] | 10,344 → 10,500 | 1.018× [1.011, 1.021] | 7,312 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,421 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,411 | 1.000× [1.000, 1.000] | 21,197 → 21,197 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,3567 → 0,3590 | 0.980× [0.966, 1.019] | 0,3785 → 0,3769 | 0.993× [0.986, 1.007] | 0,8485 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 35 → 35 | 0.971× [0.946, 1.000] | 52 → 53 | 1.019× [1.019, 1.019] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.223,40 → 1.235,60 | 0.997× [0.996, 1.015] | 1.811,10 → 1.803,40 | 0.993× [0.992, 1.018] | 1.808,50 |
| CPU di sistema | ms | 5,078 → 5,135 | 1.000× [0.992, 1.011] | 7,333 → 7,286 | 0.991× [0.984, 1.036] | 3,004 |
| CPU totale | ms | 12,234 → 12,356 | 0.997× [0.996, 1.015] | 18,111 → 18,034 | 0.993× [0.992, 1.018] | 18,085 |
| CPU utente | ms | 7,161 → 7,189 | 1.001× [0.993, 1.018] | 10,732 → 10,769 | 1.000× [0.992, 1.007] | 15,069 |
| Occupazione CPU del processo | % | 27,87 → 28,33 | 0.984× [0.969, 1.016] | 29,78 → 29,80 | 0.985× [0.985, 1.015] | 53,71 |
| RSS corrente a fine telemetria | MiB | 10,078 → 10,141 | 1.006× [1.005, 1.011] | 10,344 → 10,500 | 1.018× [1.011, 1.021] | 7,297 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,383 | 1.000× [1.000, 1.000] | 4,852 → 4,852 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 54,091 → 54,626 | 0.987× [0.955, 1.021] | 79,786 → 79,129 | 0.993× [0.992, 0.996] | 10,210 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,692 → 15,661 | 0.998× [0.993, 1.012] | 23,003 → 22,989 | 0.999× [0.995, 1.011] | 28,569 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.569,15 → 1.566,13 | 0.998× [0.993, 1.012] | 2.300,31 → 2.298,92 | 0.999× [0.995, 1.011] | 2.856,91 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 301 → 307 | 1.020× [1.017, 1.030] | 318 → 330 | 1.044× [1.028, 1.051] | 129 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 10,078 → 10,141 | 1.006× [1.005, 1.011] | 10,344 → 10,500 | 1.018× [1.011, 1.021] | 7,312 |
| Intervallo wall della telemetria | ms | 44,052 → 43,620 | 1.013× [0.980, 1.048] | 60,807 → 61,312 | 1.007× [1.004, 1.008] | 33,669 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 18,917 → 19,528 | 1.162× [0.867, 1.239] | 18,629 → 21,899 | 1.194× [1.122, 1.230] | 12,903 |
| Commit | ms | 18,917 → 19,528 | 1.162× [0.867, 1.239] | 18,629 → 21,899 | 1.194× [1.122, 1.230] | 6,264 |
| Caricamento con tutte le fasi previste | ms | 49,849 → 50,583 | 1.060× [0.945, 1.085] | 73,709 → 74,933 | 1.016× [1.002, 1.083] | 43,038 |
| Righe, tutte le fasi previste | righe/s | 200.607,5 → 197.694,4 | 0.943× [0.922, 1.059] | 135.668,0 → 133.452,6 | 0.985× [0.924, 0.998] | 232.354,1 |
| Consolidamento | ms | — | — | 23,059 → 22,983 | 0.961× [0.958, 1.090] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 547.885,16 → 535.676,02 | 0.978× [0.965, 1.322] | 555.555,56 → 596.943,65 | 1.080× [0.985, 1.157] | 75.711,69 |
| Caricamento durevole | ms | 49,849 → 50,583 | 1.060× [0.945, 1.085] | 49,825 → 52,839 | 1.042× [1.021, 1.080] | 43,038 |
| Righe durevoli | righe/s | 200.607,5 → 197.694,4 | 0.943× [0.922, 1.059] | 200.700,8 → 189.252,5 | 0.960× [0.926, 0.979] | 232.354,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 51.237,38 → 46.547,57 | 0.864× [0.810, 0.993] | 46.655,72 → 50.462,23 | 1.082× [0.977, 1.114] | 56.232,22 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 380.865,33 → 355.037,99 | 0.941× [0.897, 0.953] | 377.358,49 → 378.501,14 | 1.003× [0.994, 1.152] | 3.152,09 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 218.579,23 → 250.513,55 | 0.964× [0.896, 1.401] | 256.963,72 → 240.952,24 | 0.979× [0.781, 1.072] | 757,44 |
| Caricamento SQL | ms | 30,931 → 30,881 | 0.998× [0.997, 1.006] | 31,175 → 30,940 | 0.990× [0.926, 0.994] | 30,135 |
| Righe caricate | righe/s | 323.296,3 → 323.824,6 | 1.002× [0.994, 1.003] | 320.771,1 → 323.204,9 | 1.010× [1.006, 1.079] | 331.841,0 |
| Apertura e DDL | ms | 21,260 → 21,806 | 1.038× [1.014, 1.051] | 21,064 → 20,869 | 0.977× [0.948, 1.059] | 8,671 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 266.652,45 → 310.077,52 | 1.154× [1.029, 1.242] | 240.963,86 → 313.322,47 | 1.158× [1.136, 1.300] | 44.993,97 |
| Riapertura | µs | 244,917 → 257,209 | 1.039× [1.033, 1.055] | 245,333 → 248,375 | 1.012× [0.987, 1.059] | 742,708 |
| Transazione con rollback | µs | 42,625 → 50,875 | 1.184× [1.073, 1.237] | 39,166 → 41,666 | 1.016× [0.998, 1.145] | 16,334 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.666,93 → 27.335,10 | 0.951× [0.928, 0.979] | 27.668,79 → 26.431,67 | 0.955× [0.945, 0.991] | 7.310,39 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 80,500 → 82,917 | 1.030× [1.005, 1.143] | 77,833 → 79,125 | 1.017× [0.986, 1.342] | 28,625 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,083 → 1,042 | 1.001× [0.686, 1.042] | 1,042 → 1,042 | 0.960× [0.935, 1.042] | 13,041 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,958 → 1 | 1.044× [0.881, 1.091] | 0,916 → 0,958 | 1.046× [0.919, 1.046] | 12,542 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,750 → 4,875 | 1.026× [0.912, 1.035] | 4,709 → 4,125 | 0.876× [0.854, 0.980] | 14,250 |
| Equi-JOIN · prima chiamata | µs | 68,084 → 70,167 | 1.138× [1.031, 1.329] | 65,042 → 69,375 | 1.066× [1.003, 1.251] | 36,917 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18 → 18,500 | 1.056× [1.005, 1.077] | 18,667 → 18,166 | 0.950× [0.929, 1.261] | 17 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,667 → 14,333 | 1.049× [1.036, 1.055] | 13,667 → 13,667 | 1.009× [0.889, 1.013] | 15,167 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,459 → 35,708 | 1.135× [0.803, 1.284] | 34,541 → 32,541 | 0.918× [0.818, 0.984] | 21,250 |
| SUM filtrata · prima chiamata | µs | 789,875 → 786,083 | 1.012× [0.983, 1.075] | 776,375 → 778,500 | 1.012× [0.999, 1.047] | 334,042 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,584 → 1,792 | 1.131× [1.125, 1.131] | 1,666 → 1,791 | 1.027× [1.023, 1.075] | 317,208 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,459 → 1,583 | 1.085× [1.028, 1.148] | 1,458 → 1,542 | 1.030× [0.974, 1.058] | 315,166 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,792 → 6,958 | 1.024× [0.988, 1.087] | 6,667 → 6,625 | 0.956× [0.800, 0.994] | 318,833 |
| GROUP BY COUNT · prima chiamata | ms | 1,680 → 1,659 | 0.992× [0.980, 1.000] | 1,673 → 1,678 | 1.003× [0.999, 1.013] | 1,382 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.109× [0.800, 1.370] | 0,003 → 0,003 | 1.000× [0.936, 1.379] | 1,320 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.100× [1.064, 1.206] | 0,003 → 0,003 | 1.065× [0.941, 1.131] | 1,314 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,008 | 0.938× [0.624, 1.142] | 0,008 → 0,009 | 0.990× [0.947, 1.195] | 1,325 |
| Ricerca puntuale · prima chiamata | µs | 47,042 → 47,750 | 0.972× [0.967, 1.202] | 106,041 → 102 | 0.969× [0.938, 1.058] | 30,792 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,709 → 2,333 | 0.861× [0.851, 0.862] | 2,750 → 2,291 | 0.821× [0.800, 0.955] | 22,333 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,084 → 2,083 | 1.000× [0.908, 1.040] | 2,208 → 2,042 | 1.000× [0.925, 1.021] | 18,750 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6 → 6,459 | 1.093× [0.979, 1.123] | 7,125 → 6,542 | 0.918× [0.848, 1.107] | 23,750 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 162,458 → 154,125 | 0.986× [0.949, 1.033] | 250,166 → 241,709 | 1.012× [0.926, 1.044] | 157,334 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33 → 32,458 | 0.991× [0.962, 1.003] | 34,125 → 32,917 | 0.950× [0.926, 1.074] | 137,917 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,500 → 31,666 | 1.001× [0.996, 1.015] | 31,500 → 31,541 | 0.995× [0.953, 1.004] | 133,500 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 43,917 → 50,583 | 1.166× [1.142, 1.172] | 46,583 → 52,416 | 1.123× [1.116, 1.223] | 140,583 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,562 → 11,500 | 0.999× [0.995, 1.001] | 11,516 → 11,516 | 1.000× [0.996, 1.004] | 7,953 |
| Picco RSS, consolidamento | MiB | — | — | 13 → 13,031 | 1.004× [0.998, 1.006] | — |
| Picco RSS, caricamento sql | MiB | 8,172 → 8,094 | 0.992× [0.990, 0.996] | 8,125 → 8,109 | 0.994× [0.992, 1.000] | 7,953 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,594 → 6,562 | 0.998× [0.993, 1.000] | 6,578 → 6,578 | 0.998× [0.995, 1.005] | 6,500 |
| Picco RSS | MiB | 12,594 → 12,547 | 0.998× [0.996, 1.015] | 14,188 → 14,188 | 1.000× [0.996, 1.015] | 8,625 |
| Picco RSS, riapertura | MiB | 12,594 → 12,547 | 0.998× [0.996, 1.015] | 14,188 → 14,188 | 1.000× [0.996, 1.015] | 8,531 |
| Picco RSS, transazione con rollback | MiB | 12,578 → 12,531 | 0.999× [0.996, 1.015] | 14,172 → 14,156 | 1.001× [0.996, 1.015] | 8,516 |
| RSS corrente | MiB | 12,594 → 12,547 | 0.998× [0.996, 1.015] | 14,188 → 14,188 | 1.000× [0.996, 1.015] | 8,625 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7563 → 0,7445 | 0.959× [0.930, 1.036] | 0,7236 → 0,7143 | 0.988× [0.943, 0.998] | 1,0234 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 41 → 40 | 0.976× [0.929, 1.026] | 59 → 61 | 1.017× [1.000, 1.034] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.187,30 → 4.178 | 0.997× [0.996, 1.012] | 5.331,50 → 5.299 | 0.997× [0.972, 1.002] | 4.842,60 |
| CPU di sistema | ms | 8,135 → 7,939 | 0.977× [0.976, 1.065] | 12,475 → 12,336 | 1.000× [0.982, 1.123] | 6,589 |
| CPU totale | ms | 41,873 → 41,780 | 0.997× [0.996, 1.012] | 53,315 → 52,990 | 0.997× [0.972, 1.002] | 48,426 |
| CPU utente | ms | 33,738 → 33,793 | 1.001× [1.000, 1.002] | 40,755 → 40,619 | 0.996× [0.935, 1.008] | 41,837 |
| Occupazione CPU del processo | % | 55,64 → 54,37 | 0.953× [0.944, 1.025] | 54,50 → 53,44 | 0.978× [0.944, 0.980] | 74,15 |
| RSS corrente a fine telemetria | MiB | 12,594 → 12,547 | 0.998× [0.996, 1.015] | 14,188 → 14,188 | 1.000× [0.996, 1.015] | 8,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 75,783 → 74,217 | 0.957× [0.933, 1.028] | 112,063 → 110,049 | 0.977× [0.947, 1.008] | 28,608 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 56,972 → 57,210 | 1.002× [0.997, 1.008] | 70,979 → 70,748 | 0.996× [0.990, 1.011] | 68,002 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.697,19 → 5.721,03 | 1.002× [0.997, 1.008] | 7.097,88 → 7.074,80 | 0.996× [0.990, 1.011] | 6.800,21 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 462 → 461 | 1.000× [0.998, 1.030] | 564 → 566 | 1.004× [0.996, 1.028] | 213 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 12,594 → 12,547 | 0.998× [0.996, 1.015] | 14,188 → 14,188 | 1.000× [0.996, 1.015] | 8,625 |
| Intervallo wall della telemetria | ms | 75,256 → 76,844 | 1.045× [0.973, 1.072] | 98,090 → 99,884 | 1.024× [0.992, 1.056] | 66,224 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 75,232 → 73,105 | 0.972× [0.955, 1.003] | 73,851 → 75,262 | 1.020× [0.978, 1.043] | 31,949 |
| Commit | ms | 75,232 → 73,105 | 0.972× [0.955, 1.003] | 73,851 → 75,262 | 1.020× [0.978, 1.043] | 8,927 |
| Caricamento con tutte le fasi previste | ms | 364,132 → 363,266 | 0.993× [0.978, 0.998] | 495,773 → 493,957 | 1.000× [0.996, 1.006] | 354,537 |
| Righe, tutte le fasi previste | righe/s | 274.625,6 → 275.280,1 | 1.007× [1.002, 1.023] | 201.705,1 → 202.446,6 | 1.000× [0.994, 1.004] | 282.057,7 |
| Consolidamento | ms | — | — | 128,956 → 129,947 | 1.008× [0.991, 1.047] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 512.820,51 → 535.790,83 | 1.089× [0.925, 1.147] | 571.363,27 → 552.913,86 | 1.009× [0.931, 1.030] | 515,11 |
| Caricamento durevole | ms | 364,132 → 363,266 | 0.993× [0.978, 0.998] | 364,791 → 364,010 | 0.998× [0.985, 1.005] | 354,537 |
| Righe durevoli | righe/s | 274.625,6 → 275.280,1 | 1.007× [1.002, 1.023] | 274.129,7 → 274.717,5 | 1.002× [0.995, 1.016] | 282.057,7 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 53.003,72 → 51.194,89 | 0.962× [0.711, 1.123] | 51.085,05 → 51.612,90 | 0.997× [0.960, 1.060] | 56.442,96 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 156.656,33 → 184.610,84 | 0.957× [0.902, 1.718] | 210.517,45 → 274.589,49 | 1.217× [0.958, 1.304] | 191,41 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 174.155,35 → 184.897,57 | 0.920× [0.845, 1.168] | 232.991,61 → 204.766,98 | 0.865× [0.752, 1.220] | 52,00 |
| Caricamento SQL | ms | 288,900 → 290,162 | 0.991× [0.984, 1.004] | 290,940 → 288,748 | 0.986× [0.986, 1.001] | 322,530 |
| Righe caricate | righe/s | 346.140,5 → 344.635,3 | 1.009× [0.996, 1.017] | 343.713,4 → 346.322,7 | 1.014× [0.999, 1.014] | 310.048,5 |
| Apertura e DDL | ms | 21,067 → 22,156 | 1.047× [1.014, 1.068] | 21,091 → 20,534 | 0.971× [0.926, 1.065] | 8,362 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 262.577,46 → 277.746,92 | 0.944× [0.921, 1.224] | 270.899,93 → 314.129,55 | 1.160× [0.977, 1.387] | 47.412,24 |
| Riapertura | µs | 281,167 → 261,208 | 0.875× [0.812, 1.165] | 283,500 → 279,042 | 0.985× [0.961, 0.986] | 740,792 |
| Transazione con rollback | µs | 54,708 → 51,042 | 0.914× [0.814, 1.156] | 52,833 → 54,125 | 0.986× [0.980, 1.269] | 19,459 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.260,29 → 27.137,04 | 0.997× [0.995, 1.006] | 27.093,96 → 27.094,25 | 1.014× [0.955, 1.021] | 7.357,91 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,118 → 0,109 | 0.990× [0.855, 0.995] | 0,112 → 0,109 | 0.944× [0.930, 1.372] | 2,464 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.894× [0.857, 1.040] | 0,001 → 0,001 | 1.039× [0.893, 1.091] | 1,940 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,001 → 0,000875 | 0.833× [0.808, 1.143] | 0,000917 → 0,000958 | 0.999× [0.958, 1.150] | 1,906 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.977× [0.868, 1.110] | 0,005 → 0,005 | 1.048× [0.971, 1.065] | 1,983 |
| Equi-JOIN · prima chiamata | µs | 69,083 → 66,500 | 0.963× [0.821, 1.040] | 65,750 → 69,333 | 1.094× [1.054, 1.145] | 36,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,250 → 16,541 | 0.959× [0.880, 1.490] | 18,500 → 16,292 | 0.912× [0.764, 0.992] | 17,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14,292 → 13,958 | 0.977× [0.926, 1.094] | 13,625 → 13,917 | 0.994× [0.988, 1.057] | 15,250 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,875 → 30,916 | 1.093× [0.804, 1.502] | 32,208 → 30,334 | 1.000× [0.887, 1.020] | 22,334 |
| SUM filtrata · prima chiamata | ms | 8,533 → 8,395 | 0.978× [0.943, 1.021] | 8,097 → 7,987 | 0.990× [0.979, 1.036] | 5,253 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.091× [0.913, 1.814] | 0,002 → 0,002 | 0.930× [0.894, 1.000] | 5,219 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.055× [1.025, 1.325] | 0,002 → 0,002 | 0.948× [0.920, 0.973] | 5,206 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,023 → 0,018 | 0.840× [0.481, 1.089] | 0,016 → 0,011 | 0.798× [0.715, 1.095] | 5,258 |
| GROUP BY COUNT · prima chiamata | ms | 8,742 → 8,429 | 0.963× [0.897, 0.988] | 8,022 → 7,913 | 0.986× [0.982, 1.004] | 20,280 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.121× [0.949, 1.288] | 0,003 → 0,004 | 1.273× [0.896, 1.545] | 19,189 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.140× [1.033, 1.241] | 0,003 → 0,003 | 1.150× [1.032, 1.169] | 18,990 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,011 → 0,011 | 0.983× [0.896, 1.016] | 0,010 → 0,009 | 0.910× [0.671, 1.236] | 19,581 |
| Ricerca puntuale · prima chiamata | µs | 55,417 → 46,417 | 0.803× [0.802, 0.967] | 118,375 → 113,875 | 0.984× [0.951, 1.037] | 44,541 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,750 → 2,333 | 0.949× [0.836, 1.000] | 2,750 → 2,291 | 0.803× [0.474, 1.033] | 20,833 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,167 → 2,167 | 0.945× [0.923, 1.020] | 2,083 → 2,041 | 0.980× [0.889, 1.020] | 18,417 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,792 → 7,541 | 1.110× [1.088, 1.216] | 5,959 → 6,417 | 1.077× [0.967, 1.134] | 22,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 171 → 157,500 | 0.921× [0.748, 1.063] | 260,500 → 265,917 | 1.017× [0.979, 1.044] | 159,041 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34,334 → 32,292 | 0.941× [0.928, 0.996] | 34,792 → 32,916 | 0.950× [0.914, 1.006] | 135,958 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,458 → 31,542 | 1.003× [1.000, 1.004] | 31,334 → 31,625 | 1.009× [0.991, 1.017] | 131,375 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 49,625 → 50,750 | 0.987× [0.982, 1.075] | 50,417 → 50,958 | 1.041× [0.993, 1.042] | 139 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,891 → 13,859 | 0.998× [0.997, 0.999] | 13,906 → 13,859 | 0.997× [0.989, 0.998] | 9,312 |
| Picco RSS, consolidamento | MiB | — | — | 14,656 → 14,672 | 1.001× [0.994, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 8,156 → 8,078 | 0.992× [0.989, 0.994] | 8,156 → 8,078 | 0.992× [0.981, 0.992] | 9,312 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,578 → 6,562 | 0.995× [0.995, 0.998] | 6,594 → 6,547 | 0.993× [0.991, 0.995] | 6,516 |
| Picco RSS | MiB | 14,938 → 15,109 | 1.012× [0.989, 1.015] | 15,906 → 15,969 | 1.007× [0.989, 1.010] | 11,594 |
| Picco RSS, riapertura | MiB | 14,938 → 15,109 | 1.012× [0.989, 1.015] | 15,906 → 15,969 | 1.007× [0.989, 1.010] | 11,594 |
| Picco RSS, transazione con rollback | MiB | 14,906 → 15,078 | 1.012× [0.988, 1.015] | 15,891 → 15,953 | 1.007× [0.989, 1.009] | 11,562 |
| RSS corrente | MiB | 14,938 → 15,109 | 1.012× [0.989, 1.015] | 15,906 → 15,969 | 1.007× [0.989, 1.010] | 11,594 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2642 → 1,2705 | 1.006× [0.994, 1.016] | 1,1962 → 1,1957 | 1.000× [0.999, 1.001] | 1,2928 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 56 → 55 | 1.018× [0.887, 1.039] | 126 → 127 | 0.992× [0.992, 1.024] | 36 |
| CPU totale per riga logica del carico | ns/riga | 3.693,03 → 3.686,44 | 0.996× [0.977, 0.998] | 4.840,98 → 4.815,05 | 1.003× [0.989, 1.005] | 5.096,37 |
| CPU di sistema | ms | 56,919 → 57,101 | 0.979× [0.973, 1.021] | 102,541 → 102,738 | 1.002× [0.995, 1.028] | 79,877 |
| CPU totale | ms | 369,303 → 368,644 | 0.996× [0.977, 0.998] | 484,098 → 481,505 | 1.003× [0.989, 1.005] | 509,637 |
| CPU utente | ms | 312,384 → 312,905 | 0.991× [0.978, 1.002] | 380,150 → 378,767 | 0.996× [0.987, 1.006] | 430,301 |
| Occupazione CPU del processo | % | 91,13 → 90,99 | 1.000× [0.997, 1.001] | 90,02 → 89,78 | 0.997× [0.996, 1.003] | 96,68 |
| RSS corrente a fine telemetria | MiB | 14,938 → 15,109 | 1.012× [0.989, 1.015] | 15,906 → 15,969 | 1.007× [0.989, 1.010] | 11,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 163,169 → 163,612 | 1.004× [1.003, 1.020] | 237,996 → 238,748 | 1.000× [0.992, 1.007] | 38,518 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 513,577 → 515,027 | 0.996× [0.990, 1.003] | 643,149 → 643,130 | 1.000× [0.991, 1.009] | 679,242 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.135,77 → 5.150,27 | 0.996× [0.990, 1.003] | 6.431,49 → 6.431,30 | 1.000× [0.991, 1.009] | 6.792,42 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 612 → 624 | 1.020× [0.984, 1.025] | 674 → 679 | 1.012× [0.985, 1.016] | 403 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 14,938 → 15,109 | 1.012× [0.989, 1.015] | 15,906 → 15,969 | 1.007× [0.989, 1.010] | 11,594 |
| Intervallo wall della telemetria | ms | 406,237 → 405,137 | 0.996× [0.980, 0.997] | 538,021 → 536,327 | 1.000× [0.993, 1.008] | 525,629 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 597,833 → 587,386 | 1.092× [0.927, 1.109] | 580,481 → 582,158 | 1.014× [0.984, 1.015] | 108,593 |
| Commit | ms | 597,833 → 587,386 | 1.092× [0.927, 1.109] | 580,481 → 582,158 | 1.014× [0.984, 1.015] | 9,445 |
| Caricamento con tutte le fasi previste | s | 3,474 → 3,486 | 1.004× [1.003, 1.011] | 4,638 → 4,661 | 1.005× [0.990, 1.047] | 3,316 |
| Righe, tutte le fasi previste | righe/s | 287.846,0 → 286.853,5 | 0.996× [0.990, 0.997] | 215.629,9 → 214.569,0 | 0.995× [0.956, 1.010] | 301.574,3 |
| Consolidamento | s | — | — | 1,200 → 1,200 | 1.000× [0.947, 1.219] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 547.945,21 → 530.954,66 | 0.991× [0.868, 1.044] | 555.617,29 → 528.708,89 | 0.931× [0.917, 1.040] | 41,78 |
| Caricamento durevole | s | 3,474 → 3,486 | 1.004× [1.003, 1.011] | 3,437 → 3,460 | 1.006× [0.992, 1.007] | 3,316 |
| Righe durevoli | righe/s | 287.846,0 → 286.853,5 | 0.996× [0.990, 0.997] | 290.931,7 → 288.994,5 | 0.994× [0.993, 1.008] | 301.574,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 47.885,38 → 50.847,63 | 1.062× [0.956, 1.116] | 49.895,22 → 51.216,39 | 1.047× [1.010, 1.063] | 56.312,01 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 94.041,53 → 134.080,61 | 1.381× [1.047, 1.574] | 142.857,14 → 117.994,10 | 0.826× [0.752, 1.168] | 17,49 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 100.591,48 → 94.711,32 | 1.046× [0.781, 1.056] | 108.594,14 → 117.991,32 | 1.142× [0.571, 1.291] | 4,77 |
| Caricamento SQL | s | 2,867 → 2,856 | 0.990× [0.987, 1.020] | 2,877 → 2,875 | 1.005× [0.987, 1.010] | 3,211 |
| Righe caricate | righe/s | 348.785,6 → 350.160,3 | 1.010× [0.981, 1.013] | 347.538,2 → 347.821,0 | 0.995× [0.990, 1.013] | 311.431,1 |
| Apertura e DDL | ms | 22,274 → 22,830 | 1.060× [1.005, 1.205] | 23,436 → 24,922 | 1.074× [0.702, 1.160] | 11,173 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 268.456,38 → 305.362,16 | 0.992× [0.837, 1.371] | 239.509,48 → 307.692,31 | 1.228× [0.982, 1.464] | 44.626,52 |
| Riapertura | ms | 0,349 → 0,363 | 1.041× [0.897, 1.272] | 0,328 → 0,344 | 1.093× [0.987, 1.223] | 1,040 |
| Transazione con rollback | µs | 57,417 → 65,875 | 1.163× [0.932, 1.167] | 55,167 → 65,083 | 1.113× [0.981, 1.224] | 27,167 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.848,79 → 27.179,82 | 0.990× [0.926, 1.012] | 28.382,16 → 26.584,01 | 0.988× [0.929, 0.990] | 7.339,45 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,093 → 0,122 | 1.297× [1.045, 1.651] | 0,111 → 0,124 | 0.963× [0.883, 1.120] | 22,167 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.039× [1.000, 1.480] | 0,001 → 0,001 | 1.000× [0.834, 1.000] | 23,807 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000917 → 0,000958 | 1.045× [0.909, 1.045] | 0,000875 → 0,000917 | 1.000× [0.815, 1.048] | 22,217 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.053× [0.937, 1.061] | 0,005 → 0,005 | 1.114× [1.070, 1.137] | 24,188 |
| Equi-JOIN · prima chiamata | µs | 66,583 → 76,208 | 1.145× [1.052, 1.237] | 64,708 → 75,833 | 1.089× [0.896, 1.183] | 39 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,125 → 17,291 | 0.977× [0.904, 1.047] | 17,333 → 18,083 | 1.036× [0.993, 1.199] | 16,875 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,875 → 13,917 | 1.009× [0.951, 1.041] | 13,709 → 13,708 | 1.000× [0.976, 1.027] | 15,209 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,875 → 27,958 | 0.877× [0.726, 1.091] | 35,042 → 30,334 | 0.837× [0.814, 0.926] | 21,334 |
| SUM filtrata · prima chiamata | ms | 74,777 → 82,374 | 1.091× [1.027, 1.152] | 73,869 → 75,933 | 0.988× [0.970, 1.028] | 58,873 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.916× [0.872, 0.975] | 0,002 → 0,002 | 1.044× [1.042, 1.170] | 57,790 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.973× [0.921, 1.026] | 0,002 → 0,002 | 1.000× [0.921, 1.027] | 55,698 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,045 → 0,030 | 0.707× [0.593, 0.988] | 0,028 → 0,034 | 1.210× [0.811, 1.448] | 59,336 |
| GROUP BY COUNT · prima chiamata | ms | 83,038 → 88,128 | 1.044× [1.009, 1.114] | 77,423 → 78,482 | 0.967× [0.956, 1.045] | 211,429 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.924× [0.889, 1.352] | 0,003 → 0,003 | 1.147× [0.987, 1.227] | 209,188 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.032× [0.910, 1.060] | 0,003 → 0,003 | 1.080× [1.064, 1.109] | 205,149 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,037 → 0,037 | 1.000× [0.962, 1.248] | 0,034 → 0,030 | 0.824× [0.674, 1.499] | 213,517 |
| Ricerca puntuale · prima chiamata | µs | 72,250 → 77,667 | 1.075× [0.936, 1.136] | 128,417 → 141,500 | 0.940× [0.914, 1.165] | 105,958 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,583 → 2,333 | 1.037× [0.783, 1.113] | 2,750 → 2,208 | 0.803× [0.457, 0.917] | 22,500 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,125 → 2,042 | 0.961× [0.942, 1.060] | 2,208 → 2 | 0.868× [0.827, 1.039] | 20,500 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,875 → 7 | 1.018× [0.897, 1.255] | 7,250 → 6,917 | 0.954× [0.840, 1.782] | 24,375 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 169,708 → 175,917 | 1.037× [0.950, 1.058] | 328,208 → 332,416 | 1.013× [0.984, 1.048] | 171,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,208 → 33 | 0.994× [0.974, 1.014] | 33,625 → 32,625 | 1.002× [0.956, 1.033] | 135,875 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,291 → 31,792 | 1.016× [0.997, 1.020] | 31,542 → 31,708 | 1.013× [0.991, 1.015] | 132,792 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 48,125 → 52,417 | 1.055× [0.942, 1.274] | 48,209 → 55,333 | 1.090× [1.033, 1.197] | 140,208 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 13,969 → 13,984 | 1.001× [0.997, 1.006] | 13,969 → 14 | 1.001× [0.994, 1.021] | 9,484 |
| Picco RSS, consolidamento | MiB | — | — | 14,297 → 14,359 | 1.004× [0.995, 1.025] | — |
| Picco RSS, caricamento sql | MiB | 8,156 → 8,109 | 0.998× [0.987, 1.000] | 8,141 → 8,141 | 0.996× [0.990, 1.035] | 9,484 |
| File principale | MiB | 129,797 → 129,797 | 1.000× [1.000, 1.000] | 240,469 → 240,469 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,10 → 136,10 | 1.000× [1.000, 1.000] | 252,15 → 252,15 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,562 | 0.998× [0.998, 1.005] | 6,562 → 6,578 | 1.002× [1.000, 1.005] | 6,500 |
| Picco RSS | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,875 |
| Picco RSS, riapertura | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,875 |
| Picco RSS, transazione con rollback | MiB | 15,062 → 15,219 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.027] | 11,875 |
| RSS corrente | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,734 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,186 → 5,186 | 1.000× [1.000, 1.000] | 5,360 → 5,360 | 1.000× [0.997, 1.006] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,941 → 2,941 | 1.000× [1.000, 1.000] | 5,631 → 5,631 | 1.000× [0.997, 1.006] | 0,881 |
| Potenza media attribuita | W | 1,3672 → 1,3434 | 0.981× [0.973, 0.984] | 1,2988 → 1,2926 | 0.995× [0.963, 1.004] | 1,3109 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 147 → 160 | 1.649× [0.603, 4.238] | 724 → 690 | 1.079× [0.883, 1.095] | 115 |
| CPU totale per riga logica del carico | ns/riga | 3.604,38 → 3.590,15 | 0.997× [0.973, 1.009] | 4.726,79 → 4.717,88 | 1.004× [0.995, 1.016] | 5.082,10 |
| CPU di sistema | ms | 486,975 → 492,136 | 0.980× [0.952, 1.202] | 965,044 → 961,939 | 0.997× [0.989, 1.057] | 736,017 |
| CPU totale | s | 3,604 → 3,590 | 0.997× [0.973, 1.009] | 4,727 → 4,718 | 1.004× [0.995, 1.016] | 5,082 |
| CPU utente | s | 3,133 → 3,083 | 0.983× [0.976, 1.000] | 3,761 → 3,752 | 1.006× [0.996, 1.006] | 4,343 |
| Occupazione CPU del processo | % | 98,54 → 97,04 | 0.990× [0.962, 0.998] | 97,53 → 97,51 | 1.000× [0.974, 1.002] | 99,38 |
| RSS corrente a fine telemetria | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,719 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 44 → 4 | 0.029× [0.000, 0.091] | 32 |
| Velocità di lettura attribuita | KiB/s | 0 → 0 | — | 9,052 → 0,797 | 0.027× [0.000, 0.092] | 6,330 |
| Byte scritti attribuiti dal sistema | GiB | 0,657 → 0,657 | 1.000× [1.000, 1.000] | 1,259 → 1,259 | 1.000× [0.997, 1.006] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 183,056 → 181,793 | 0.989× [0.989, 0.993] | 265,961 → 264,752 | 0.995× [0.956, 1.014] | 39,444 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 5,028 → 4,977 | 0.991× [0.984, 0.992] | 6,299 → 6,288 | 0.999× [0.997, 1.004] | 6,704 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.027,55 → 4.977,23 | 0.991× [0.984, 0.992] | 6.298,78 → 6.287,70 | 0.999× [0.997, 1.004] | 6.703,74 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 622 → 632 | 1.000× [0.998, 1.029] | 657 → 655 | 0.997× [0.986, 1.044] | 422 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 15,078 → 15,234 | 0.999× [0.999, 1.018] | 15,625 → 15,594 | 0.998× [0.990, 1.028] | 11,875 |
| Intervallo wall della telemetria | s | 3,678 → 3,703 | 1.011× [1.007, 1.011] | 4,846 → 4,868 | 1.005× [0.993, 1.043] | 5,114 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 80,94 → 79,45 | 1.009× [0.977, 1.026] | 78,09 → 78,59 | 1.006× [0.976, 1.096] | 84,54 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.055,76 → 1.096,17 | 1.015× [0.991, 1.038] | 1.082,60 → 1.088,01 | 0.976× [0.967, 1.008] | 48.181,09 |
| DELETE batch · frequenza di servizio | op/s | 74,87 → 74,14 | 1.011× [0.980, 1.023] | 72,84 → 73,31 | 1.006× [0.976, 1.087] | 84,38 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 95,42 → 92,15 | 1.016× [0.957, 1.036] | 91,68 → 91,76 | 0.997× [0.987, 1.098] | 83,14 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.266,58 → 3.207,33 | 0.983× [0.967, 0.997] | 3.255,28 → 3.337,34 | 1.007× [0.983, 1.025] | 17.090,37 |
| INSERT batch · frequenza di servizio | op/s | 92,54 → 89,57 | 1.016× [0.958, 1.034] | 89,17 → 89,12 | 0.997× [0.988, 1.095] | 82,72 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 78,09 → 77,32 | 0.990× [0.987, 1.018] | 75,86 → 76,99 | 1.035× [0.976, 1.078] | 88,84 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 902,57 → 913,72 | 1.012× [0.949, 1.040] | 888,42 → 868,19 | 0.976× [0.945, 1.008] | 28.916,70 |
| UPDATE batch · frequenza di servizio | op/s | 71,87 → 71,29 | 0.992× [0.984, 1.020] | 69,89 → 70,68 | 1.033× [0.976, 1.067] | 88,56 |
| Consolidamento | ms | 0 → 0 | — | 12,905 → 13,868 | 1.063× [1.012, 1.084] | 0 |
| Commit in preparazione | ms | 12,499 → 13,641 | 1.017× [0.996, 1.113] | 11,451 → 13,424 | 1.184× [1.007, 1.283] | 8,462 |
| Caricamento in preparazione | ms | 2,092 → 1,607 | 0.887× [0.517, 1.025] | 1,734 → 1,675 | 0.936× [0.926, 0.996] | 0,523 |
| Preparazione | ms | 38,302 → 37,011 | 1.000× [0.932, 1.001] | 46,779 → 48,731 | 1.094× [1.009, 1.235] | 18,525 |
| Apertura e schema in preparazione | ms | 22,065 → 21,803 | 1.000× [0.892, 1.002] | 20,739 → 20,559 | 1.062× [0.983, 1.376] | 9,540 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,17 → 92,81 | 1.036× [0.983, 1.040] | 90,92 → 91,02 | 1.001× [0.992, 1.039] | 83,65 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 23.823,27 → 24.041,83 | 1.005× [0.998, 1.120] | 18.197,40 → 17.688,43 | 0.972× [0.937, 1.013] | 87.626,37 |
| DELETE singolo · frequenza di servizio | op/s | 93,78 → 92,45 | 1.036× [0.983, 1.040] | 90,47 → 90,55 | 1.001× [0.992, 1.039] | 83,56 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 93,35 → 91,14 | 1.025× [0.970, 1.032] | 90,57 → 90,16 | 0.995× [0.986, 1.029] | 84,57 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 16.585,35 → 16.169,01 | 1.006× [0.960, 1.042] | 16.667,59 → 16.263,14 | 0.976× [0.974, 0.984] | 70.940,55 |
| INSERT singolo · frequenza di servizio | op/s | 92,83 → 90,62 | 1.025× [0.970, 1.032] | 90,08 → 89,66 | 0.995× [0.986, 1.029] | 84,46 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 93,61 → 90,21 | 0.987× [0.964, 1.016] | 88,55 → 92,84 | 1.057× [1.004, 1.060] | 88,94 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 13.674,68 → 13.871,71 | 1.041× [0.956, 1.052] | 13.644,27 → 13.207,64 | 1.003× [0.937, 1.016] | 56.270,76 |
| UPDATE singolo · frequenza di servizio | op/s | 92,98 → 89,60 | 0.987× [0.964, 1.016] | 88,00 → 92,21 | 1.056× [1.004, 1.060] | 88,79 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 13,036 → 13,321 | 0.980× [0.963, 1.025] | 13,516 → 13,483 | 0.998× [0.913, 1.037] | 11,920 |
| DELETE batch · P95 | ms | 15,405 → 15,649 | 1.016× [0.983, 1.063] | 16,009 → 15,705 | 0.981× [0.838, 1.044] | 12,012 |
| DELETE batch · P99 | ms | 16,412 → 16,170 | 0.985× [0.954, 1.120] | 16,781 → 16,400 | 0.980× [0.821, 1.008] | 12,886 |
| DELETE batch · minimo dei campioni | ms | 11,222 → 11,065 | 1.028× [0.798, 1.040] | 10,835 → 11,577 | 1.050× [1.040, 1.077] | 10,807 |
| DELETE batch · massimo dei campioni | ms | 16,555 → 18,706 | 1.159× [0.951, 1.194] | 21,182 → 20,806 | 0.923× [0.783, 1.096] | 12,892 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 12,240 → 12,435 | 0.995× [0.974, 1.016] | 12,712 → 12,670 | 0.997× [0.916, 1.038] | 11,896 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,953 → 14,494 | 1.017× [1.003, 1.062] | 14,545 → 14,291 | 0.975× [0.835, 1.045] | 11,989 |
| DELETE batch, commit e checkpoint · P99 | ms | 14,941 → 14,696 | 0.983× [0.955, 1.119] | 15,325 → 14,910 | 0.976× [0.810, 1.007] | 12,856 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,409 → 10,398 | 1.050× [0.794, 1.055] | 10,229 → 10,692 | 1.049× [1.030, 1.055] | 10,788 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 15,090 → 18,109 | 1.223× [0.955, 1.269] | 20,104 → 19,991 | 0.948× [0.807, 1.083] | 12,865 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 808,812 → 762,688 | 0.994× [0.941, 1.021] | 774,834 → 776,500 | 1.041× [0.973, 1.041] | 21,334 |
| DELETE batch, esecuzione · P95 | ms | 1,497 → 1,504 | 1.013× [1.005, 1.013] | 1,480 → 1,501 | 1.010× [1.003, 1.015] | 0,025 |
| DELETE batch, esecuzione · P99 | ms | 1,510 → 1,520 | 1.005× [1.002, 1.009] | 1,490 → 1,518 | 1.019× [1.017, 1.021] | 0,029 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 586,541 → 585,292 | 0.997× [0.985, 1.021] | 577,583 → 587,333 | 1.025× [1.004, 1.032] | 7,708 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,523 → 1,539 | 1.010× [1.001, 1.025] | 1,500 → 1,533 | 1.022× [1.004, 1.024] | 0,032 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 10,762 → 11,200 | 0.988× [0.973, 1.052] | 11,387 → 10,980 | 0.995× [0.893, 0.996] | 11,923 |
| INSERT batch · P95 | ms | 12,302 → 12,606 | 0.997× [0.970, 1.062] | 12,531 → 12,605 | 1.006× [0.893, 1.054] | 12,914 |
| INSERT batch · P99 | ms | 12,777 → 13,025 | 1.027× [0.980, 1.029] | 12,946 → 13,730 | 0.987× [0.803, 1.277] | 15,563 |
| INSERT batch · minimo dei campioni | ms | 9,073 → 8,600 | 0.950× [0.896, 1.003] | 8,857 → 9,125 | 1.002× [0.957, 1.047] | 10,055 |
| INSERT batch · massimo dei campioni | ms | 12,803 → 14,269 | 1.028× [0.992, 1.160] | 13,320 → 17,946 | 1.347× [0.834, 1.414] | 18,937 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,447 → 10,873 | 0.984× [0.967, 1.056] | 10,994 → 10,659 | 0.993× [0.889, 1.006] | 11,863 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,820 → 12,371 | 1.004× [0.988, 1.065] | 12,243 → 12,365 | 1.010× [0.905, 1.060] | 12,828 |
| INSERT batch, commit e checkpoint · P99 | ms | 12,483 → 12,727 | 1.025× [0.984, 1.029] | 12,660 → 13,466 | 0.986× [0.814, 1.285] | 15,492 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,799 → 8,275 | 0.940× [0.893, 1.001] | 8,591 → 8,830 | 0.997× [0.948, 1.048] | 9,970 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,501 → 13,669 | 1.008× [0.971, 1.139] | 13,071 → 17,651 | 1.350× [0.836, 1.403] | 18,870 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 283,917 → 286,312 | 1.002× [0.980, 1.020] | 283,062 → 285,875 | 1.010× [1.009, 1.018] | 60,812 |
| INSERT batch, esecuzione · P95 | µs | 558,375 → 573,667 | 1.036× [1.001, 1.042] | 552,166 → 560,625 | 1.015× [0.988, 1.290] | 71,833 |
| INSERT batch, esecuzione · P99 | µs | 569,667 → 579,167 | 1.029× [0.992, 1.038] | 566,208 → 576,500 | 1.004× [0.978, 1.024] | 82,875 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 205,208 → 207,500 | 1.003× [0.969, 1.047] | 206,750 → 209,209 | 1.014× [1.008, 1.031] | 24,750 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 573,542 → 598,750 | 1.058× [1.042, 1.071] | 586 → 593,291 | 1.000× [0.996, 1.064] | 84,291 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,627 → 13,699 | 1.005× [0.993, 1.023] | 14,083 → 13,997 | 0.968× [0.935, 1.029] | 11,010 |
| UPDATE batch · P95 | ms | 16,197 → 16,384 | 0.989× [0.961, 1.016] | 16,185 → 16,273 | 1.005× [0.886, 1.013] | 11,993 |
| UPDATE batch · P99 | ms | 16,920 → 17,478 | 1.010× [0.966, 1.073] | 17,177 → 16,871 | 1.019× [0.874, 1.260] | 16,069 |
| UPDATE batch · minimo dei campioni | ms | 11,492 → 11,645 | 1.013× [0.989, 1.132] | 11,541 → 11,768 | 1.013× [1.003, 1.033] | 10,797 |
| UPDATE batch · massimo dei campioni | ms | 16,984 → 21,154 | 1.195× [0.973, 1.246] | 17,306 → 17,577 | 1.016× [0.904, 1.259] | 18,925 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,695 → 12,769 | 1.012× [0.974, 1.031] | 13,060 → 12,894 | 0.970× [0.910, 1.021] | 10,972 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,627 → 14,820 | 0.974× [0.957, 1.016] | 14,678 → 14,711 | 1.002× [0.878, 1.013] | 11,967 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,223 → 15,919 | 1.012× [0.963, 1.091] | 15,644 → 15,468 | 1.019× [0.869, 1.292] | 16,036 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,821 → 10,941 | 1.011× [0.989, 1.139] | 10,760 → 11,074 | 1.012× [1.007, 1.043] | 10,773 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 15,358 → 19,571 | 1.163× [0.970, 1.274] | 15,763 → 16,016 | 1.016× [0.899, 1.315] | 18,888 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 0,883 → 0,913 | 1.036× [0.887, 1.061] | 0,961 → 1,125 | 1.144× [0.955, 1.223] | 0,034 |
| UPDATE batch, esecuzione · P95 | ms | 1,572 → 1,575 | 1.000× [0.999, 1.002] | 1,556 → 1,567 | 1.008× [1.005, 1.009] | 0,046 |
| UPDATE batch, esecuzione · P99 | ms | 1,584 → 1,592 | 1.003× [1.003, 1.006] | 1,568 → 1,576 | 1.007× [1.005, 1.013] | 0,059 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 605,375 → 610,083 | 1.009× [0.980, 1.014] | 611,667 → 613,916 | 1.031× [1.001, 1.037] | 13,042 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 1,599 → 1,599 | 0.987× [0.908, 1.002] | 1,571 → 1,583 | 1.008× [0.984, 1.009] | 0,069 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,820 → 10,866 | 0.926× [0.918, 1.045] | 10,912 → 10,924 | 1.001× [0.926, 1.006] | 11,999 |
| DELETE singolo · P95 | ms | 11,943 → 11,915 | 0.997× [0.992, 0.998] | 12,803 → 12,787 | 1.004× [0.999, 1.031] | 12,065 |
| DELETE singolo · P99 | ms | 16,941 → 12,869 | 0.829× [0.702, 0.864] | 12,881 → 12,864 | 0.999× [0.932, 1.014] | 17,713 |
| DELETE singolo · minimo dei campioni | ms | 8,815 → 8,882 | 1.008× [0.990, 1.119] | 8,835 → 8,894 | 1.005× [0.990, 1.122] | 10,047 |
| DELETE singolo · massimo dei campioni | ms | 18,496 → 14,872 | 0.825× [0.643, 1.007] | 14,211 → 15,038 | 1.021× [0.967, 1.058] | 19,794 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,775 → 10,818 | 0.926× [0.919, 1.043] | 10,881 → 10,889 | 1.001× [0.926, 1.005] | 11,988 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,881 → 11,880 | 0.998× [0.991, 1.000] | 12,753 → 12,729 | 1.005× [0.998, 1.033] | 12,056 |
| DELETE singolo, commit e checkpoint · P99 | ms | 16,907 → 12,818 | 0.827× [0.700, 0.863] | 12,821 → 12,806 | 0.999× [0.929, 1.009] | 17,709 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,776 → 8,842 | 1.008× [0.990, 1.120] | 8,800 → 8,864 | 1.005× [0.989, 1.122] | 10,025 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 18,436 → 14,828 | 0.825× [0.643, 1.007] | 13,614 → 13,534 | 0.994× [0.877, 1.053] | 19,773 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 34,666 → 34,480 | 1.009× [0.838, 1.016] | 34,229 → 39,125 | 1.143× [1.002, 1.281] | 12 |
| DELETE singolo, esecuzione · P95 | µs | 62,167 → 61,083 | 0.984× [0.944, 1.003] | 64,083 → 60,541 | 0.930× [0.927, 1.022] | 14,583 |
| DELETE singolo, esecuzione · P99 | µs | 64,375 → 67,417 | 1.068× [0.931, 1.069] | 73,875 → 78,250 | 1.195× [0.803, 1.272] | 17,291 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,708 → 22,125 | 0.960× [0.943, 1.027] | 22,583 → 22,584 | 1.006× [0.971, 1.127] | 4,209 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,065 → 0,073 | 0.942× [0.933, 1.125] | 1,439 → 1,304 | 1.045× [0.888, 1.229] | 0,020 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,594 → 10,876 | 0.981× [0.958, 1.042] | 11,200 → 11,150 | 0.996× [0.932, 1.013] | 11,874 |
| INSERT singolo · P95 | ms | 12,568 → 12,331 | 0.997× [0.939, 1.030] | 12,422 → 12,433 | 1.001× [0.974, 1.006] | 11,988 |
| INSERT singolo · P99 | ms | 12,733 → 14,467 | 1.144× [1.073, 1.260] | 12,663 → 13,027 | 1.029× [1.016, 1.224] | 12,162 |
| INSERT singolo · minimo dei campioni | ms | 8,494 → 9,118 | 1.004× [0.999, 1.073] | 8,748 → 9,212 | 1.040× [0.993, 1.053] | 10,040 |
| INSERT singolo · massimo dei campioni | ms | 18,589 → 17,710 | 0.953× [0.797, 1.432] | 14,841 → 13,029 | 1.024× [0.751, 1.440] | 15,928 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,507 → 10,804 | 0.982× [0.955, 1.044] | 11,143 → 11,077 | 0.994× [0.932, 1.013] | 11,858 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,488 → 12,290 | 0.998× [0.940, 1.033] | 12,380 → 12,388 | 1.001× [0.976, 1.006] | 11,968 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,643 → 14,390 | 1.147× [1.076, 1.262] | 12,597 → 12,933 | 1.027× [1.015, 1.222] | 12,145 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,448 → 9,075 | 1.005× [1.004, 1.074] | 8,662 → 9,172 | 1.040× [0.996, 1.059] | 10,016 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 18,557 → 17,615 | 0.949× [0.797, 1.438] | 14,744 → 12,948 | 1.024× [0.750, 1.444] | 15,901 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 53,626 → 53 | 0.995× [0.924, 1.039] | 52,146 → 54,042 | 1.077× [1.022, 1.108] | 14,354 |
| INSERT singolo, esecuzione · P95 | µs | 93,291 → 98,375 | 1.024× [0.995, 1.054] | 90,708 → 93,750 | 1.027× [1.022, 1.036] | 18,833 |
| INSERT singolo, esecuzione · P99 | µs | 104,459 → 105,875 | 0.980× [0.963, 1.043] | 100 → 96,916 | 0.986× [0.966, 1.006] | 23,417 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30,334 → 30 | 0.989× [0.871, 1.038] | 32,042 → 31,542 | 0.962× [0.956, 1.056] | 5,417 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 108,792 → 114,875 | 0.955× [0.937, 1.056] | 113,500 → 104,541 | 0.936× [0.921, 1.043] | 24,709 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 10,616 → 11,229 | 0.995× [0.989, 1.058] | 11,274 → 10,747 | 0.943× [0.940, 1.006] | 11,055 |
| UPDATE singolo · P95 | ms | 12,214 → 12,075 | 0.996× [0.958, 1.029] | 12,329 → 12,508 | 1.015× [0.923, 1.022] | 12,013 |
| UPDATE singolo · P99 | ms | 12,612 → 12,542 | 1.019× [0.948, 1.270] | 14,477 → 12,820 | 0.872× [0.860, 0.939] | 13,885 |
| UPDATE singolo · minimo dei campioni | ms | 8,944 → 9,555 | 1.039× [0.996, 1.072] | 9,468 → 9,482 | 1.003× [0.948, 1.033] | 9,976 |
| UPDATE singolo · massimo dei campioni | ms | 12,727 → 17,083 | 1.342× [1.283, 1.375] | 17,274 → 13,037 | 0.748× [0.716, 0.919] | 17,942 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,553 → 11,141 | 0.995× [0.988, 1.056] | 11,187 → 10,678 | 0.943× [0.942, 1.006] | 11,037 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,090 → 11,957 | 0.994× [0.964, 1.026] | 12,273 → 12,394 | 1.010× [0.923, 1.018] | 11,989 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,504 → 12,459 | 1.026× [0.946, 1.275] | 14,419 → 12,748 | 0.871× [0.862, 0.936] | 13,851 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 8,889 → 9,502 | 1.039× [0.997, 1.073] | 9,410 → 9,382 | 1.001× [0.948, 1.030] | 9,956 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,586 → 17,026 | 1.353× [1.292, 1.379] | 17,211 → 12,921 | 0.744× [0.713, 0.913] | 17,922 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 66,500 → 65,166 | 0.983× [0.971, 0.986] | 65,792 → 66,938 | 1.017× [0.970, 1.023] | 17,771 |
| UPDATE singolo, esecuzione · P95 | µs | 123,208 → 123,667 | 1.002× [0.963, 1.027] | 122 → 124,958 | 1.073× [1.002, 1.102] | 25,083 |
| UPDATE singolo, esecuzione · P99 | µs | 141,334 → 132,458 | 0.969× [0.937, 1.019] | 125 → 137,458 | 1.118× [1.037, 1.160] | 33,292 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 43,375 → 44,333 | 1.026× [0.862, 1.041] | 43,959 → 45,916 | 0.998× [0.966, 1.052] | 6,166 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 144,333 → 145,750 | 0.956× [0.375, 1.010] | 174,333 → 196,208 | 1.060× [0.987, 1.333] | 40,041 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,734 → 80,188 | 1.000× [0.992, 1.001] | 80,234 → 80,375 | 1.000× [0.997, 1.010] | 0,020 |
| File principale | MiB | 66,125 → 66,125 | 1.000× [1.000, 1.000] | 66,422 → 66,422 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,430 → 1,430 | 1.000× [1.000, 1.000] | 1,427 → 1,427 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0538 → 0,0576 | 1.071× [0.965, 1.181] | 0,0517 → 0,0502 | 0.979× [0.939, 1.003] | 0,0054 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.128 → 8.149 | 1.003× [1.001, 1.008] | 8.196 → 8.165 | 0.989× [0.965, 1.010] | 8.246 |
| CPU di sistema | ms | 695,455 → 687,979 | 0.965× [0.947, 0.999] | 682,388 → 696,882 | 1.005× [0.991, 1.023] | 346,536 |
| CPU totale | s | 1,539 → 1,524 | 0.997× [0.953, 1.006] | 1,536 → 1,554 | 1.006× [0.999, 1.012] | 0,393 |
| CPU utente | ms | 846,768 → 836,253 | 1.011× [0.959, 1.025] | 854,279 → 856,756 | 1.003× [0.995, 1.018] | 46,600 |
| Occupazione CPU del processo | % | 20,57 → 20,15 | 0.980× [0.976, 1.011] | 19,80 → 20,57 | 1.012× [1.000, 1.062] | 5,58 |
| RSS corrente a fine telemetria | MiB | 9,844 → 9,859 | 1.000× [0.995, 1.005] | 10,250 → 10,078 | 0.989× [0.983, 0.991] | 7,156 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,590 → 94,590 | 1.000× [1.000, 1.000] | 94,754 → 94,754 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 12,635 → 12,313 | 1.014× [0.974, 1.024] | 12,228 → 12,380 | 1.012× [0.988, 1.056] | 1,666 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 418,184 → 428,658 | 1.056× [0.991, 1.153] | 400,687 → 378,927 | 0.950× [0.927, 0.991] | 37,913 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 130 → 123 | 0.939× [0.915, 0.984] | 143 → 124 | 0.867× [0.865, 0.888] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,844 → 9,859 | 1.000× [0.995, 1.005] | 10,250 → 10,078 | 0.989× [0.983, 0.991] | 7,156 |
| Intervallo wall della telemetria | s | 7,487 → 7,682 | 0.986× [0.977, 1.027] | 7,749 → 7,654 | 0.988× [0.947, 1.012] | 7,042 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 80,34 → 82,12 | 1.009× [0.981, 1.061] | 80,99 → 84,23 | 1.044× [0.976, 1.065] | 89,77 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.184,68 → 1.122,59 | 0.783× [0.777, 1.016] | 1.276,85 → 1.154,43 | 0.982× [0.899, 1.029] | 50.446,96 |
| DELETE batch · frequenza di servizio | op/s | 75,24 → 76,52 | 1.009× [0.967, 1.037] | 75,87 → 78,47 | 1.034× [0.976, 1.063] | 89,59 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 93,68 → 93,98 | 1.016× [0.954, 1.020] | 95,68 → 98,01 | 1.031× [0.999, 1.035] | 90,87 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.362,52 → 3.444,74 | 0.901× [0.865, 1.062] | 3.838,56 → 3.634,10 | 0.964× [0.928, 1.003] | 16.647,00 |
| INSERT batch · frequenza di servizio | op/s | 91,13 → 91,59 | 1.011× [0.953, 1.021] | 93,35 → 95,38 | 1.029× [0.997, 1.035] | 90,30 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,08 → 80,87 | 1.045× [1.000, 1.049] | 80,64 → 81,08 | 1.029× [0.990, 1.036] | 89,81 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.159,64 → 1.123,20 | 0.969× [0.912, 1.102] | 1.124,74 → 1.137,39 | 0.960× [0.935, 1.127] | 25.293,82 |
| UPDATE batch · frequenza di servizio | op/s | 74,98 → 75,47 | 1.040× [1.006, 1.040] | 75,63 → 75,42 | 1.029× [0.988, 1.035] | 89,51 |
| Consolidamento | ms | 0 → 0 | — | 17,091 → 17,162 | 0.956× [0.928, 1.065] | 0 |
| Commit in preparazione | ms | 16,772 → 15,414 | 0.919× [0.820, 0.948] | 15,237 → 14,674 | 0.997× [0.815, 1.021] | 8,207 |
| Caricamento in preparazione | ms | 3,992 → 4,172 | 1.045× [0.764, 1.392] | 3,702 → 3,675 | 1.012× [0.887, 1.274] | 5,069 |
| Preparazione | ms | 41,595 → 39,184 | 0.957× [0.901, 1.000] | 56,920 → 57,324 | 1.000× [0.991, 1.014] | 22,920 |
| Apertura e schema in preparazione | ms | 21,210 → 20,853 | 0.998× [0.939, 1.013] | 19,998 → 21,278 | 1.047× [0.986, 1.138] | 9,784 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 93,08 → 93,82 | 0.990× [0.976, 1.039] | 93,36 → 94,99 | 1.038× [0.977, 1.057] | 89,44 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 24.945,43 → 20.480,39 | 0.899× [0.821, 0.967] | 3.030,67 → 3.156,09 | 1.041× [0.915, 1.227] | 79.337,69 |
| DELETE singolo · frequenza di servizio | op/s | 92,68 → 93,45 | 0.989× [0.976, 1.038] | 90,47 → 92,21 | 1.039× [0.984, 1.052] | 89,33 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 91,99 → 95,34 | 1.030× [1.013, 1.051] | 95,56 → 99,35 | 1.046× [1.014, 1.053] | 88,43 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 17.109,21 → 15.026,76 | 0.878× [0.874, 1.001] | 18.725,87 → 20.320,10 | 1.043× [0.982, 1.085] | 69.223,55 |
| INSERT singolo · frequenza di servizio | op/s | 91,50 → 94,69 | 1.030× [1.012, 1.049] | 95,07 → 98,86 | 1.045× [1.014, 1.053] | 88,28 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 89,12 → 91,70 | 1.085× [0.972, 1.107] | 93,63 → 94,23 | 0.997× [0.977, 1.033] | 90,73 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 14.948,13 → 13.447,26 | 0.967× [0.900, 1.017] | 13.985,99 → 14.199,94 | 1.015× [1.005, 1.020] | 45.355,59 |
| UPDATE singolo · frequenza di servizio | op/s | 88,47 → 91,08 | 1.083× [0.972, 1.106] | 93,04 → 93,58 | 0.997× [0.978, 1.033] | 90,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 12,857 → 12,921 | 1.015× [0.961, 1.058] | 12,938 → 12,276 | 0.965× [0.947, 1.011] | 10,967 |
| DELETE batch · P95 | ms | 14,593 → 14,748 | 0.954× [0.941, 1.061] | 14,786 → 14,711 | 0.995× [0.919, 1.100] | 11,915 |
| DELETE batch · minimo dei campioni | ms | 10,870 → 10,730 | 0.987× [0.906, 1.042] | 10,971 → 10,843 | 0.907× [0.899, 0.999] | 10,115 |
| DELETE batch · massimo dei campioni | ms | 15,003 → 14,790 | 0.915× [0.722, 1.064] | 19,805 → 15,711 | 0.792× [0.791, 1.272] | 11,932 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,996 → 12,149 | 1.013× [0.947, 1.041] | 12,038 → 11,600 | 0.972× [0.964, 1.020] | 10,947 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,762 → 13,284 | 1.002× [0.906, 1.009] | 13,271 → 13,233 | 0.997× [0.911, 1.057] | 11,886 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,257 → 10,131 | 0.988× [0.901, 1.059] | 10,329 → 10,184 | 0.910× [0.886, 1.009] | 10,098 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 14,281 → 13,325 | 0.888× [0.733, 1.012] | 19,055 → 15,010 | 0.788× [0.744, 1.362] | 11,910 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 746,646 → 763,271 | 1.026× [1.022, 1.507] | 720,062 → 696,542 | 0.995× [0.967, 1.017] | 21,042 |
| DELETE batch, esecuzione · P95 | ms | 1,488 → 1,491 | 1.004× [0.874, 1.833] | 1,482 → 1,483 | 1.004× [0.998, 1.005] | 0,024 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 581 → 595,292 | 1.025× [0.994, 1.025] | 587,583 → 587,375 | 1.004× [0.977, 1.016] | 10,916 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,522 → 1,501 | 0.989× [0.986, 1.715] | 1,488 → 1,499 | 0.997× [0.990, 1.011] | 0,025 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,862 → 10,883 | 0.981× [0.976, 1.073] | 10,811 → 10,373 | 0.959× [0.947, 0.988] | 10,958 |
| INSERT batch · P95 | ms | 12,429 → 12,042 | 0.998× [0.968, 1.061] | 11,873 → 11,961 | 0.981× [0.970, 1.057] | 11,018 |
| INSERT batch · minimo dei campioni | ms | 9,263 → 9,505 | 1.016× [0.998, 1.098] | 9,181 → 9,195 | 0.975× [0.974, 1.072] | 10,809 |
| INSERT batch · massimo dei campioni | ms | 12,496 → 12,835 | 1.050× [1.001, 1.183] | 11,891 → 12,145 | 0.997× [0.940, 1.042] | 12,062 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,610 → 10,587 | 0.980× [0.972, 1.068] | 10,506 → 10,105 | 0.962× [0.951, 0.988] | 10,899 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,073 → 11,744 | 1.008× [0.973, 1.054] | 11,549 → 11,483 | 0.983× [0.967, 1.025] | 10,958 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 9,050 → 9,169 | 1.023× [0.994, 1.104] | 8,949 → 8,960 | 0.971× [0.971, 1.065] | 10,756 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,076 → 12,548 | 1.045× [1.001, 1.194] | 11,610 → 11,925 | 0.995× [0.945, 1.053] | 11,989 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 287,396 → 299,271 | 1.139× [1.041, 1.171] | 266,271 → 258,021 | 1.005× [0.969, 1.051] | 61,250 |
| INSERT batch, esecuzione · P95 | µs | 419,125 → 343,083 | 1.023× [0.619, 1.116] | 324,958 → 334,375 | 1.030× [1.009, 1.092] | 68,583 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 205,625 → 214,250 | 1.042× [1.041, 1.120] | 208,333 → 215,250 | 1.036× [0.986, 1.056] | 35,250 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 447,625 → 363,125 | 0.973× [0.616, 1.150] | 337,958 → 408,875 | 1.268× [0.916, 1.706] | 76,250 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 13,383 → 13,162 | 0.966× [0.961, 0.997] | 13,175 → 12,969 | 0.965× [0.954, 1.005] | 10,975 |
| UPDATE batch · P95 | ms | 14,961 → 14,306 | 0.935× [0.928, 1.009] | 15,011 → 14,969 | 0.946× [0.932, 1.016] | 11,932 |
| UPDATE batch · minimo dei campioni | ms | 12,171 → 11,696 | 0.964× [0.901, 0.981] | 11,938 → 11,725 | 0.966× [0.952, 0.982] | 10,868 |
| UPDATE batch · massimo dei campioni | ms | 15,470 → 15,282 | 0.988× [0.984, 1.052] | 15,398 → 15,190 | 1.004× [0.987, 1.019] | 11,951 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,440 → 12,385 | 0.961× [0.958, 1.008] | 12,314 → 12,188 | 0.967× [0.958, 1.005] | 10,933 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,914 → 13,176 | 0.947× [0.930, 1.077] | 13,640 → 13,648 | 0.992× [0.979, 1.008] | 11,893 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,453 → 10,997 | 0.960× [0.904, 0.964] | 11,192 → 11,003 | 0.965× [0.938, 0.986] | 10,829 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 14,096 → 13,733 | 0.974× [0.938, 1.056] | 13,875 → 13,820 | 0.996× [0.986, 1.022] | 11,918 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | µs | 799,396 → 791,896 | 1.038× [0.980, 1.065] | 780,376 → 743,624 | 0.961× [0.953, 1.013] | 34,770 |
| UPDATE batch, esecuzione · P95 | ms | 1,550 → 1,547 | 0.998× [0.995, 1.132] | 1,551 → 1,563 | 1.008× [0.992, 1.014] | 0,052 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 610,416 → 617,042 | 1.006× [1.003, 1.011] | 617,208 → 612,125 | 0.992× [0.992, 1.013] | 21 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 1,558 → 1,560 | 1.001× [1.000, 1.518] | 1,565 → 1,586 | 1.007× [0.987, 1.038] | 0,056 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,850 → 10,878 | 1.003× [0.957, 1.005] | 10,860 → 10,306 | 0.949× [0.914, 0.999] | 10,989 |
| DELETE singolo · P95 | ms | 12,443 → 11,868 | 0.947× [0.935, 1.006] | 11,909 → 11,950 | 1.010× [0.931, 1.076] | 11,983 |
| DELETE singolo · minimo dei campioni | ms | 8,956 → 8,936 | 0.998× [0.994, 1.085] | 8,888 → 7,890 | 0.888× [0.874, 1.096] | 10,856 |
| DELETE singolo · massimo dei campioni | ms | 12,780 → 11,909 | 0.935× [0.856, 1.003] | 22,423 → 20,177 | 0.897× [0.869, 1.002] | 12,971 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,804 → 10,848 | 1.004× [0.958, 1.006] | 10,806 → 10,263 | 0.950× [0.916, 0.999] | 10,975 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,352 → 11,841 | 0.949× [0.935, 1.007] | 11,849 → 11,915 | 1.010× [0.933, 1.078] | 11,956 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,919 → 8,903 | 0.998× [0.991, 1.081] | 8,857 → 7,856 | 0.887× [0.873, 1.095] | 10,839 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 12,717 → 11,848 | 0.935× [0.855, 1.003] | 15,710 → 14,570 | 0.942× [0.840, 0.960] | 12,957 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 35,916 → 56,396 | 1.426× [1.024, 1.683] | 32,562 → 31,688 | 0.998× [0.958, 1.058] | 12,188 |
| DELETE singolo, esecuzione · P95 | µs | 62,500 → 63,791 | 1.009× [0.764, 1.047] | 63,083 → 58,750 | 0.931× [0.836, 1.193] | 15,709 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22 → 22,542 | 1.025× [1.011, 1.214] | 22,917 → 22,916 | 1.036× [0.987, 1.111] | 5,584 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,063 → 0,068 | 0.979× [0.835, 1.078] | 5,870 → 5,606 | 0.955× [0.791, 1.120] | 0,026 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,766 → 10,608 | 0.983× [0.975, 1.020] | 10,799 → 10,064 | 0.966× [0.921, 0.992] | 10,984 |
| INSERT singolo · P95 | ms | 11,905 → 11,694 | 1.004× [0.945, 1.007] | 11,754 → 11,201 | 0.956× [0.935, 1.042] | 11,910 |
| INSERT singolo · minimo dei campioni | ms | 9,214 → 8,883 | 0.989× [0.910, 1.006] | 8,859 → 8,852 | 0.989× [0.970, 1.053] | 10,747 |
| INSERT singolo · massimo dei campioni | ms | 15,724 → 11,797 | 0.750× [0.634, 0.957] | 12,263 → 11,896 | 0.970× [0.726, 0.997] | 17,941 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,668 → 10,537 | 0.984× [0.973, 1.019] | 10,712 → 10,006 | 0.966× [0.924, 0.989] | 10,964 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,819 → 11,614 | 1.002× [0.943, 1.010] | 11,669 → 11,163 | 0.960× [0.935, 1.046] | 11,891 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,179 → 8,826 | 0.989× [0.909, 1.007] | 8,815 → 8,791 | 0.987× [0.968, 1.054] | 10,727 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 15,595 → 11,717 | 0.751× [0.633, 0.959] | 12,227 → 11,855 | 0.970× [0.723, 0.999] | 17,925 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 51,688 → 67,583 | 1.308× [1.006, 1.486] | 45,688 → 46,854 | 1.037× [1.017, 1.045] | 14,230 |
| INSERT singolo, esecuzione · P95 | µs | 98,250 → 93,416 | 1.034× [0.951, 1.043] | 83,750 → 74,125 | 0.840× [0.674, 1.060] | 18,375 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30,084 → 30,667 | 1.087× [1.019, 1.205] | 31,792 → 30,125 | 0.883× [0.874, 1.161] | 7,666 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 101,209 → 105,375 | 1.041× [0.739, 1.194] | 89,208 → 83 | 0.930× [0.788, 1.002] | 18,709 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 11,307 → 11,039 | 0.903× [0.900, 1.072] | 10,707 → 10,599 | 0.993× [0.972, 1.025] | 10,976 |
| UPDATE singolo · P95 | ms | 12,396 → 11,760 | 0.928× [0.900, 0.997] | 11,589 → 11,485 | 0.991× [0.968, 1.025] | 11,959 |
| UPDATE singolo · minimo dei campioni | ms | 9,612 → 9,583 | 0.978× [0.943, 0.997] | 9,575 → 9,665 | 1.009× [0.984, 1.038] | 10,038 |
| UPDATE singolo · massimo dei campioni | ms | 14,429 → 12,330 | 0.877× [0.697, 1.001] | 11,959 → 11,779 | 0.985× [0.938, 1.026] | 11,980 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,211 → 10,973 | 0.903× [0.900, 1.071] | 10,638 → 10,533 | 0.997× [0.972, 1.026] | 10,949 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,333 → 11,674 | 0.930× [0.898, 0.996] | 11,526 → 11,438 | 0.992× [0.969, 1.023] | 11,917 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 9,528 → 9,436 | 0.975× [0.943, 0.995] | 9,526 → 9,606 | 1.008× [0.974, 1.040] | 10,019 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 14,371 → 12,260 | 0.872× [0.695, 1.001] | 11,840 → 11,708 | 0.989× [0.938, 1.024] | 11,927 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 63,167 → 71,854 | 1.052× [1.033, 1.150] | 65,438 → 63,520 | 1.022× [0.971, 1.023] | 19,312 |
| UPDATE singolo, esecuzione · P95 | µs | 86,875 → 100,167 | 1.140× [0.795, 1.327] | 118,917 → 123,750 | 1.041× [1.037, 1.147] | 47,667 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 44,917 → 47,875 | 1.066× [1.054, 1.105] | 48,125 → 46,500 | 0.917× [0.891, 1.123] | 9,916 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 154,917 → 122,958 | 0.732× [0.692, 0.996] | 161,250 → 148,792 | 0.923× [0.909, 0.993] | 52,458 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,625 → 14,984 | 1.006× [1.000, 1.056] | 16,344 → 16,609 | 1.013× [1.006, 1.016] | 0,133 |
| File principale | MiB | 14,141 → 14,141 | 1.000× [1.000, 1.000] | 15,859 → 15,859 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,345 | 1.000× [1.000, 1.000] | 1,332 → 1,332 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,0982 → 0,0754 | 0.775× [0.683, 0.833] | 0,1094 → 0,1092 | 0.999× [0.946, 1.086] | 0,0057 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.636 → 1.607 | 0.986× [0.972, 0.999] | 1.624 → 1.615 | 0.994× [0.982, 1.009] | 1.547 |
| CPU di sistema | ms | 115,208 → 124,298 | 1.096× [1.079, 1.122] | 106,357 → 108,469 | 1.020× [0.981, 1.032] | 64,925 |
| CPU totale | ms | 373,476 → 405,619 | 1.086× [1.079, 1.164] | 363,575 → 371,554 | 1.007× [0.959, 1.022] | 76,685 |
| CPU utente | ms | 258,268 → 281,321 | 1.089× [1.072, 1.183] | 257,218 → 263,085 | 0.996× [0.950, 1.023] | 12,711 |
| Occupazione CPU del processo | % | 22,99 → 25,12 | 1.093× [1.054, 1.181] | 23,31 → 24,45 | 1.031× [0.967, 1.049] | 5,68 |
| RSS corrente a fine telemetria | MiB | 12,062 → 11,797 | 0.978× [0.963, 1.000] | 12,281 → 12,312 | 0.999× [0.997, 1.021] | 8,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,020 → 19,020 | 1.000× [1.000, 1.000] | 21,117 → 21,117 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 11,875 → 12,051 | 1.006× [0.977, 1.015] | 13,330 → 13,640 | 1.024× [1.009, 1.027] | 2,566 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 157,975 → 121,713 | 0.770× [0.673, 0.853] | 173,352 → 165,872 | 0.976× [0.921, 1.077] | 7,694 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 187 → 165 | 0.882× [0.796, 0.994] | 184 → 181 | 0.984× [0.934, 1.046] | 124 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,062 → 11,797 | 0.978× [0.963, 1.000] | 12,281 → 12,312 | 0.999× [0.997, 1.021] | 8,688 |
| Intervallo wall della telemetria | s | 1,602 → 1,578 | 0.994× [0.985, 1.024] | 1,584 → 1,548 | 0.976× [0.974, 0.991] | 1,350 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 87,26 → 86,64 | 0.993× [0.966, 1.070] | 81,71 → 88,89 | 1.088× [0.905, 1.212] | 83,58 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.635,36 → 1.630,66 | 1.002× [0.986, 1.002] | 1.626,42 → 1.631,47 | 1.003× [1.003, 1.005] | 93.752,93 |
| DELETE batch · frequenza di servizio | op/s | 82,82 → 82,27 | 0.993× [0.968, 1.065] | 77,78 → 84,27 | 1.083× [0.909, 1.201] | 83,50 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 90,00 → 87,54 | 1.014× [0.939, 1.017] | 90,89 → 94,07 | 1.035× [0.919, 1.132] | 86,30 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.519,49 → 4.432,13 | 0.977× [0.973, 1.074] | 4.443,63 → 4.415,02 | 1.006× [0.992, 1.011] | 28.301,89 |
| INSERT batch · frequenza di servizio | op/s | 88,26 → 85,85 | 1.014× [0.940, 1.018] | 89,04 → 92,10 | 1.034× [0.920, 1.130] | 86,10 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 79,78 → 79,01 | 1.005× [0.942, 1.015] | 78,93 → 87,30 | 1.126× [0.948, 1.134] | 91,10 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.583,98 → 1.579,47 | 0.994× [0.987, 1.010] | 1.583,08 → 1.565,80 | 0.990× [0.981, 1.000] | 46.420,95 |
| UPDATE batch · frequenza di servizio | op/s | 75,95 → 75,28 | 1.005× [0.945, 1.014] | 75,18 → 82,69 | 1.119× [0.950, 1.126] | 90,89 |
| Consolidamento | ms | 0 → 0 | — | 69,715 → 63,608 | 0.912× [0.910, 0.931] | 0 |
| Commit in preparazione | ms | 53,178 → 51,579 | 0.963× [0.935, 0.988] | 51,629 → 47,423 | 0.914× [0.907, 0.951] | 14,602 |
| Caricamento in preparazione | ms | 21,690 → 21,362 | 0.985× [0.980, 0.999] | 21,407 → 21,461 | 0.984× [0.974, 1.022] | 48,423 |
| Preparazione | ms | 94,387 → 93,678 | 0.977× [0.959, 1.017] | 162,709 → 153,286 | 0.939× [0.928, 0.954] | 73,125 |
| Apertura e schema in preparazione | ms | 19,579 → 20,656 | 1.000× [0.989, 1.128] | 19,948 → 20,678 | 0.985× [0.969, 1.063] | 10,117 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 97,81 → 92,29 | 0.973× [0.939, 1.034] | 41,48 → 44,30 | 1.070× [1.017, 1.093] | 83,66 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 40.769,73 → 41.521,92 | 1.022× [1.018, 1.024] | 64,71 → 67,58 | 1.044× [0.957, 1.073] | 110.424,03 |
| DELETE singolo · frequenza di servizio | op/s | 97,58 → 92,09 | 0.973× [0.939, 1.034] | 25,64 → 26,76 | 1.039× [1.037, 1.060] | 83,58 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 96,63 → 97,11 | 1.010× [0.955, 1.078] | 91,24 → 101,17 | 1.109× [1.008, 1.376] | 83,84 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 26.431,72 → 25.974,03 | 1.033× [0.943, 1.035] | 26.162,94 → 28.168,75 | 1.077× [1.026, 1.151] | 156.184,92 |
| INSERT singolo · frequenza di servizio | op/s | 96,28 → 96,74 | 1.010× [0.956, 1.077] | 90,92 → 100,81 | 1.109× [1.008, 1.375] | 83,79 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 85,84 → 90,16 | 1.067× [1.032, 1.213] | 88,62 → 93,32 | 1.053× [0.977, 1.149] | 93,95 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 11.534,82 → 11.631,69 | 1.005× [1.000, 1.089] | 9.969,53 → 12.058,31 | 1.196× [1.170, 1.231] | 105.418,51 |
| UPDATE singolo · frequenza di servizio | op/s | 85,21 → 89,46 | 1.066× [1.032, 1.212] | 87,80 → 92,56 | 1.054× [0.979, 1.149] | 93,86 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 12,071 → 11,946 | 0.988× [0.931, 1.027] | 12,860 → 11,686 | 0.909× [0.846, 1.106] | 11,974 |
| DELETE batch · minimo dei campioni | ms | 11,945 → 11,885 | 0.985× [0.911, 1.076] | 12,793 → 10,949 | 0.856× [0.772, 1.007] | 10,984 |
| DELETE batch · massimo dei campioni | ms | 12,950 → 12,650 | 1.002× [0.972, 1.047] | 12,917 → 12,965 | 1.004× [0.877, 1.179] | 11,984 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,456 → 11,328 | 0.988× [0.927, 1.029] | 12,242 → 11,054 | 0.903× [0.838, 1.112] | 11,965 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 11,338 → 11,272 | 0.985× [0.906, 1.080] | 12,175 → 10,340 | 0.849× [0.761, 1.008] | 10,972 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 12,342 → 12,029 | 1.002× [0.969, 1.049] | 12,297 → 12,355 | 1.005× [0.871, 1.189] | 11,976 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 609,625 → 611,042 | 1.002× [0.995, 1.016] | 614,708 → 611,416 | 0.995× [0.988, 1.001] | 8,792 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 609,500 → 608,375 | 0.995× [0.992, 1.009] | 612,500 → 608,542 | 0.996× [0.986, 0.997] | 7,583 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 616,292 → 620,417 | 1.007× [0.995, 1.017] | 619,292 → 615,416 | 0.994× [0.992, 1.019] | 15,333 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 11,030 → 11,716 | 1.049× [0.989, 1.091] | 11,078 → 10,979 | 0.991× [0.910, 1.093] | 11,895 |
| INSERT batch · minimo dei campioni | ms | 10,633 → 11,402 | 1.036× [0.970, 1.097] | 10,864 → 10,613 | 0.987× [0.833, 1.072] | 11,030 |
| INSERT batch · massimo dei campioni | ms | 11,973 → 11,828 | 0.988× [0.895, 1.009] | 11,860 → 10,990 | 0.926× [0.911, 1.096] | 11,913 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,807 → 11,490 | 1.050× [0.988, 1.092] | 10,858 → 10,744 | 0.990× [0.909, 1.094] | 11,871 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,418 → 11,178 | 1.035× [0.974, 1.098] | 10,631 → 10,389 | 0.987× [0.829, 1.074] | 11,004 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,746 → 11,603 | 0.988× [0.893, 1.009] | 11,624 → 10,773 | 0.926× [0.910, 1.097] | 11,887 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 222,959 → 225,041 | 1.012× [0.991, 1.013] | 224,791 → 223,541 | 0.983× [0.980, 1.018] | 24,333 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 215,083 → 223,041 | 1.045× [1.027, 1.051] | 219,958 → 221,167 | 1.004× [0.991, 1.015] | 23,667 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 226,417 → 229,042 | 1.013× [0.808, 1.020] | 232,458 → 230,709 | 0.996× [0.992, 0.997] | 61,250 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 13,128 → 13,353 | 1.000× [0.976, 1.046] | 13,554 → 12,273 | 0.901× [0.880, 1.018] | 11,047 |
| UPDATE batch · minimo dei campioni | ms | 12,815 → 12,885 | 1.016× [0.980, 1.067] | 12,721 → 11,617 | 0.908× [0.892, 1.021] | 10,920 |
| UPDATE batch · massimo dei campioni | ms | 13,558 → 13,596 | 0.995× [0.979, 1.062] | 13,629 → 12,391 | 0.887× [0.878, 1.117] | 11,084 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,501 → 12,727 | 1.000× [0.975, 1.050] | 12,910 → 11,645 | 0.897× [0.875, 1.015] | 11,032 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 12,191 → 12,249 | 1.016× [0.975, 1.069] | 12,094 → 10,954 | 0.900× [0.884, 1.022] | 10,880 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 12,911 → 12,976 | 0.994× [0.979, 1.067] | 13,004 → 11,766 | 0.884× [0.872, 1.124] | 11,068 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 628,500 → 626,458 | 1.000× [0.981, 1.003] | 626,875 → 627,583 | 1.002× [0.999, 1.009] | 15,333 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 621,333 → 622,416 | 1.002× [0.995, 1.009] | 624,833 → 624,917 | 0.999× [0.999, 1.011] | 14,250 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 639,958 → 643,250 | 1.005× [0.993, 1.037] | 643,333 → 664,125 | 1.032× [1.000, 1.039] | 34,875 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 10,007 → 10,907 | 1.001× [0.990, 1.100] | 10,036 → 9,003 | 0.897× [0.891, 1.216] | 11,983 |
| DELETE singolo · minimo dei campioni | ms | 9,871 → 9,865 | 0.999× [0.997, 1.000] | 9,009 → 8,903 | 0.889× [0.879, 1.110] | 11,907 |
| DELETE singolo · massimo dei campioni | ms | 10,867 → 11,808 | 1.085× [0.916, 1.092] | 98,262 → 94,207 | 0.954× [0.926, 0.980] | 11,990 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 9,983 → 10,882 | 1.001× [0.990, 1.100] | 10,011 → 8,980 | 0.897× [0.891, 1.217] | 11,970 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,848 → 9,842 | 0.999× [0.997, 1.000] | 8,982 → 8,880 | 0.888× [0.879, 1.110] | 11,884 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 10,840 → 11,782 | 1.085× [0.916, 1.093] | 52,445 → 49,342 | 0.926× [0.922, 0.951] | 11,984 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 24,042 → 23,625 | 0.938× [0.901, 1.007] | 25,584 → 23,375 | 0.893× [0.863, 1.007] | 5,042 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,542 → 22,500 | 1.009× [0.985, 1.011] | 22,041 → 22,333 | 1.017× [1.000, 1.023] | 4,209 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,028 → 0,027 | 0.981× [0.938, 1.048] | 46,312 → 44,350 | 0.958× [0.931, 1.045] | 0,018 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 10,924 → 10,267 | 0.931× [0.898, 1.009] | 10,921 → 9,044 | 0.828× [0.763, 0.946] | 11,919 |
| INSERT singolo · minimo dei campioni | ms | 8,946 → 9,495 | 1.061× [0.889, 1.158] | 10,284 → 8,961 | 0.860× [0.800, 1.022] | 11,905 |
| INSERT singolo · massimo dei campioni | ms | 11,578 → 11,563 | 0.991× [0.990, 0.999] | 11,791 → 11,759 | 1.007× [0.658, 1.009] | 11,979 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,892 → 10,214 | 0.931× [0.897, 1.009] | 10,888 → 9,013 | 0.828× [0.762, 0.946] | 11,913 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,911 → 9,452 | 1.061× [0.889, 1.159] | 10,235 → 8,925 | 0.861× [0.801, 1.021] | 11,896 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,534 → 11,519 | 0.991× [0.990, 0.999] | 11,758 → 11,720 | 1.006× [0.657, 1.010] | 11,973 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 37,500 → 33,792 | 0.891× [0.873, 1.166] | 34,583 → 35,459 | 1.021× [0.947, 1.128] | 7,083 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 31,625 → 32,250 | 1.020× [0.888, 1.020] | 33,375 → 31,625 | 0.961× [0.876, 0.965] | 4,875 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 44,167 → 44 | 1.005× [0.996, 1.097] | 48,125 → 40,458 | 0.844× [0.803, 0.868] | 7,459 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 11,744 → 11,354 | 0.967× [0.919, 0.969] | 11,105 → 10,852 | 0.977× [0.859, 1.102] | 11,066 |
| UPDATE singolo · minimo dei campioni | ms | 10,254 → 10,726 | 1.007× [0.948, 1.062] | 11,061 → 10,013 | 0.905× [0.895, 1.094] | 9,807 |
| UPDATE singolo · massimo dei campioni | ms | 12,643 → 11,455 | 0.900× [0.610, 0.989] | 12,589 → 11,364 | 0.900× [0.859, 0.962] | 11,102 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,587 → 11,301 | 0.976× [0.919, 0.977] | 11,050 → 10,802 | 0.978× [0.858, 1.102] | 11,058 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,205 → 10,573 | 1.007× [0.949, 1.052] | 11,007 → 9,964 | 0.905× [0.894, 1.095] | 9,792 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,593 → 11,401 | 0.898× [0.609, 0.980] | 12,395 → 11,215 | 0.902× [0.860, 0.965] | 11,094 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 56,291 → 55,125 | 0.979× [0.883, 1.231] | 51,208 → 50,125 | 1.002× [0.890, 1.014] | 7,667 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 48,708 → 51,084 | 1.029× [1.000, 1.076] | 49,625 → 47,041 | 0.930× [0.917, 0.994] | 6,916 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 161,541 → 151,292 | 0.921× [0.898, 0.984] | 201,250 → 149,833 | 0.779× [0.736, 0.801] | 13,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 9,766 → 9,766 | 1.000× [1.000, 1.000] | 25,828 → 25,828 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,314 → 0,314 | 1.000× [1.000, 1.000] | 1,181 → 1,181 | 1.000× [1.000, 1.000] | 0,399 |
| Potenza media attribuita | W | 0,6980 → 0,6766 | 0.962× [0.945, 1.029] | 0,7884 → 0,8114 | 1.047× [0.977, 1.084] | 0,0355 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 235 → 237 | 1.004× [1.000, 1.013] | 288 → 288 | 1.000× [0.997, 1.007] | 223 |
| CPU di sistema | ms | 20,410 → 22,755 | 1.115× [0.898, 1.159] | 39,563 → 36,216 | 0.921× [0.871, 0.963] | 7,736 |
| CPU totale | ms | 177,380 → 176,532 | 0.989× [0.979, 1.017] | 259,577 → 253,249 | 0.972× [0.971, 1.000] | 27,974 |
| CPU utente | ms | 154,803 → 153,299 | 0.990× [0.968, 1.004] | 220,262 → 218,358 | 0.988× [0.981, 1.006] | 20,363 |
| Occupazione CPU del processo | % | 48,35 → 48,26 | 0.998× [0.983, 1.034] | 56,48 → 58,13 | 1.029× [0.964, 1.077] | 12,16 |
| RSS corrente a fine telemetria | MiB | 25,719 → 25,625 | 0.996× [0.995, 0.998] | 25,984 → 25,906 | 0.996× [0.996, 0.999] | 23,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,066 → 3,066 | 1.000× [1.000, 1.000] | 30,516 → 30,516 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,373 → 8,410 | 1.009× [1.004, 1.017] | 66,392 → 70,322 | 1.059× [0.993, 1.077] | 2,071 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 257,624 → 246,259 | 0.953× [0.941, 1.012] | 367,645 → 364,207 | 0.989× [0.984, 1.006] | 8,349 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 804 → 792 | 0.985× [0.981, 0.996] | 806 → 789 | 0.986× [0.979, 0.989] | 992 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,719 → 25,625 | 0.996× [0.995, 0.998] | 25,984 → 25,906 | 0.996× [0.996, 0.999] | 23,625 |
| Intervallo wall della telemetria | ms | 366,244 → 364,627 | 0.991× [0.983, 0.996] | 459,625 → 433,940 | 0.944× [0.928, 1.007] | 230,089 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 5,840 |
| Preparazione e interruzione del processo figlio | ms | 39,000 → 42,703 | 1.096× [1.036, 1.106] | 55,479 → 53,446 | 0.965× [0.939, 0.971] | 28,214 |
| Riapertura | µs | 289,917 → 278,167 | 0.965× [0.934, 1.004] | 277,750 → 296 | 1.052× [0.990, 1.101] | 573,875 |
| Preparazione | ms | 39,000 → 42,703 | 1.096× [1.036, 1.106] | 55,479 → 53,446 | 0.965× [0.939, 0.971] | 28,214 |
| Verifica dei risultati | µs | 275,625 → 266,041 | 0.951× [0.737, 1.015] | 338,584 → 328,250 | 0.986× [0.918, 1.040] | 186,542 |
| Durata totale del recupero nel processo padre | ms | 0,587 → 0,563 | 0.946× [0.841, 1.017] | 0,636 → 0,643 | 1.041× [0.950, 1.045] | 6,849 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 592 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,906 → 6,906 | 1.000× [1.000, 1.000] | 7,109 → 7,094 | 0.998× [0.998, 1.004] | 6,703 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,1436 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 11 |
| CPU di sistema | µs | 336 → 311 | 0.920× [0.769, 1.006] | 344 → 352 | 1.058× [0.936, 1.063] | 778 |
| CPU totale | ms | 0,596 → 0,571 | 0.945× [0.842, 1.016] | 0,644 → 0,647 | 1.034× [0.951, 1.047] | 1,101 |
| CPU utente | µs | 260 → 255 | 0.977× [0.955, 1.027] | 300 → 298 | 1.000× [0.968, 1.033] | 321 |
| Occupazione CPU del processo | % | 101,50 → 101,45 | 0.999× [0.998, 1.002] | 101,39 → 101,48 | 1.001× [0.993, 1.002] | 15,70 |
| RSS corrente a fine telemetria | MiB | 6,906 → 6,906 | 1.000× [1.000, 1.000] | 7,109 → 7,094 | 0.998× [0.998, 1.004] | 6,688 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,281 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 9,126 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 0 | — | 0 → 0 | — | 983,498 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 95 → 96 | 1.011× [1.011, 1.011] | 107 → 108 | 1.009× [1.000, 1.038] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,906 → 6,906 | 1.000× [1.000, 1.000] | 7,109 → 7,094 | 0.998× [0.998, 1.004] | 6,703 |
| Intervallo wall della telemetria | ms | 0,587 → 0,563 | 0.946× [0.841, 1.017] | 0,636 → 0,643 | 1.041× [0.950, 1.045] | 6,849 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,361 |
| Preparazione e interruzione del processo figlio | ms | 50,894 → 52,261 | 1.027× [1.008, 1.058] | 68,890 → 68,505 | 0.975× [0.954, 1.029] | 31,029 |
| Riapertura | µs | 280,666 → 283,875 | 0.999× [0.984, 1.018] | 283,417 → 279,917 | 0.983× [0.976, 1.049] | 560,750 |
| Preparazione | ms | 50,894 → 52,261 | 1.027× [1.008, 1.058] | 68,890 → 68,505 | 0.975× [0.954, 1.029] | 31,029 |
| Verifica dei risultati | ms | 1,645 → 1,661 | 1.010× [0.988, 1.035] | 1,930 → 1,931 | 1.000× [0.960, 1.001] | 1,609 |
| Durata totale del recupero nel processo padre | ms | 1,937 → 1,960 | 1.011× [0.988, 1.026] | 2,222 → 2,221 | 0.999× [0.962, 1.006] | 8,796 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,312 → 8,297 | 0.998× [0.994, 1.000] | 8,469 → 8,484 | 1.002× [0.998, 1.002] | 8,172 |
| WAL prima della riapertura | KiB | 0 → 0 | — | 0 → 0 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0 | — | 0 → 0 | — | 0,3264 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 10 |
| CPU di sistema | µs | 534 → 531 | 0.994× [0.975, 1.019] | 599 → 615 | 1.030× [0.907, 1.038] | 935 |
| CPU totale | ms | 1,945 → 1,969 | 1.011× [0.987, 1.027] | 2,234 → 2,230 | 0.998× [0.962, 1.006] | 2,505 |
| CPU utente | ms | 1,415 → 1,426 | 1.008× [0.992, 1.039] | 1,662 → 1,636 | 0.987× [0.984, 0.994] | 1,568 |
| Occupazione CPU del processo | % | 100,45 → 100,43 | 1.000× [1.000, 1.000] | 100,41 → 100,40 | 1.000× [0.999, 1.000] | 28,28 |
| RSS corrente a fine telemetria | MiB | 8,312 → 8,297 | 0.998× [0.994, 1.000] | 8,469 → 8,484 | 1.002× [0.998, 1.002] | 8,141 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,776 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 7,106 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0 | — | 0 → 0 | — | 2,886 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 184 → 185 | 1.000× [0.995, 1.011] | 195 → 197 | 1.010× [1.000, 1.015] | 178 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,312 → 8,297 | 0.998× [0.994, 1.000] | 8,469 → 8,484 | 1.002× [0.998, 1.002] | 8,172 |
| Intervallo wall della telemetria | ms | 1,937 → 1,960 | 1.011× [0.988, 1.026] | 2,222 → 2,221 | 0.999× [0.962, 1.006] | 8,796 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,945 → 13,064 | 1.011× [0.930, 1.078] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.316,05 → 9.201,93 | 0.986× [0.981, 0.999] | 6.791,84 → 6.805,62 | 1.001× [0.985, 1.011] | 8.945,86 |
| JOIN e aggregazione · frequenza di servizio | op/s | 5.213,37 → 5.104,21 | 0.975× [0.971, 1.015] | 4.431,93 → 4.328,46 | 0.977× [0.977, 0.979] | 5.237,60 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.997,92 → 5.000,47 | 0.999× [0.974, 1.010] | 4.250,53 → 4.229,48 | 0.995× [0.975, 1.005] | 4.468,61 |
| Commit in preparazione | ms | 11,798 → 12,675 | 1.085× [0.705, 1.159] | 12,726 → 12,515 | 0.983× [0.903, 1.007] | 8,514 |
| Caricamento in preparazione | ms | 1,563 → 1,528 | 0.975× [0.200, 0.980] | 1,531 → 1,596 | 1.043× [0.985, 1.092] | 0,532 |
| Preparazione | ms | 57,019 → 56,848 | 1.004× [0.835, 1.015] | 69,070 → 68,011 | 0.993× [0.983, 1.015] | 27,015 |
| Apertura e schema in preparazione | ms | 42,941 → 42,068 | 0.996× [0.964, 1.014] | 41,687 → 41,782 | 1.009× [0.953, 1.048] | 17,946 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 19.713,27 → 19.274,79 | 0.978× [0.964, 0.992] | 12.810,58 → 12.657,58 | 0.988× [0.984, 0.992] | 47.505,83 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.465,58 → 12.511,39 | 1.004× [0.976, 1.013] | 9.380,32 → 9.438,06 | 1.006× [0.991, 1.020] | 10.449,53 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 101,916 → 102,958 | 1.012× [1.003, 1.025] | 140,666 → 140,479 | 1.003× [0.995, 1.004] | 109,834 |
| Scansione completa · P95 | µs | 105,292 → 112,750 | 1.044× [1.040, 1.075] | 149,083 → 147,375 | 0.994× [0.940, 1.024] | 114,875 |
| Scansione completa · minimo dei campioni | µs | 100,750 → 102,042 | 1.013× [0.999, 1.028] | 139,625 → 139,666 | 1.003× [1.000, 1.007] | 109,084 |
| Scansione completa · massimo dei campioni | µs | 204,125 → 195,209 | 0.950× [0.940, 0.972] | 258,791 → 249,333 | 0.953× [0.943, 1.116] | 141,291 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 183,688 → 186,874 | 1.018× [1.016, 1.033] | 214,792 → 221,146 | 1.030× [1.027, 1.032] | 188,417 |
| JOIN e aggregazione · P95 | µs | 201,500 → 201,167 | 0.998× [0.997, 1.000] | 234,041 → 230 | 0.983× [0.982, 1.001] | 196,250 |
| JOIN e aggregazione · minimo dei campioni | µs | 179,583 → 182,875 | 1.016× [1.012, 1.042] | 211,708 → 217,833 | 1.029× [1.027, 1.032] | 186,083 |
| JOIN e aggregazione · massimo dei campioni | µs | 332,875 → 331 | 0.962× [0.742, 1.072] | 400,709 → 387,917 | 1.006× [0.936, 1.013] | 218,750 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 195,729 → 194,874 | 0.993× [0.989, 1.032] | 228,042 → 230,896 | 1.014× [0.995, 1.031] | 220,708 |
| Ordinamento non indicizzato · P95 | µs | 216,834 → 217,333 | 1.009× [0.991, 1.009] | 257,875 → 253,500 | 0.983× [0.951, 1.011] | 230,042 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 192,250 → 193,125 | 1.005× [0.992, 1.040] | 226,292 → 228,625 | 1.010× [1.000, 1.034] | 219,375 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 243,666 → 242,500 | 0.995× [0.987, 1.028] | 279,167 → 285,875 | 1.024× [0.996, 1.042] | 265,375 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 46,708 → 46,167 | 0.988× [0.986, 1.009] | 72,562 → 72,167 | 0.995× [0.991, 1.000] | 18,624 |
| JOIN di tre tabelle · P95 | µs | 56,417 → 70,166 | 1.157× [1.143, 1.320] | 87,958 → 87,416 | 0.997× [0.994, 1.010] | 28,500 |
| JOIN di tre tabelle · minimo dei campioni | µs | 41,292 → 41,542 | 1.001× [0.995, 1.019] | 67,583 → 67,583 | 1.000× [0.998, 1.005] | 18,167 |
| JOIN di tre tabelle · massimo dei campioni | µs | 127,875 → 116,750 | 0.913× [0.852, 1.004] | 173,708 → 178,666 | 1.057× [1.018, 1.076] | 44,125 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 77,583 → 78,125 | 1.007× [0.999, 1.024] | 104,500 → 103,916 | 0.993× [0.983, 1.014] | 91,396 |
| Funzione finestra di rango · P95 | µs | 87,042 → 86,708 | 0.977× [0.976, 1.002] | 113,083 → 113,125 | 0.998× [0.995, 1.027] | 109,375 |
| Funzione finestra di rango · minimo dei campioni | µs | 76,542 → 77,375 | 1.011× [0.991, 1.022] | 103,208 → 103 | 0.992× [0.983, 1.012] | 89,750 |
| Funzione finestra di rango · massimo dei campioni | µs | 104,416 → 106,709 | 1.036× [0.837, 1.048] | 135,583 → 128,375 | 0.974× [0.934, 1.039] | 135,125 |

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
| Potenza media attribuita | W | 1,0395 → 1,0359 | 0.998× [0.974, 1.010] | 0,7859 → 0,7800 | 0.993× [0.974, 0.999] | 0,9692 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,829 → 0,839 | 1.023× [0.850, 1.025] | 1,470 → 1,465 | 1.010× [0.992, 1.014] | 0,278 |
| CPU totale | ms | 13,771 → 13,904 | 1.010× [0.994, 1.016] | 17,082 → 17,139 | 1.005× [1.002, 1.015] | 14,049 |
| CPU utente | ms | 12,948 → 13,079 | 1.010× [1.005, 1.016] | 15,611 → 15,670 | 1.004× [1.003, 1.016] | 13,767 |
| Occupazione CPU del processo | % | 100,07 → 100,06 | 1.000× [1.000, 1.000] | 100,06 → 100,06 | 1.000× [1.000, 1.000] | 100,06 |
| RSS corrente a fine telemetria | MiB | 9,703 → 9,641 | 0.994× [0.986, 1.015] | 9,953 → 9,906 | 0.995× [0.994, 1.002] | 7,234 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,293 → 14,344 | 1.004× [0.990, 1.008] | 13,417 → 13,378 | 0.997× [0.988, 1.002] | 13,608 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 89 → 83 | 0.921× [0.883, 0.988] | 94 → 84 | 0.923× [0.894, 0.947] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,703 → 9,641 | 0.994× [0.986, 1.015] | 9,953 → 9,906 | 0.995× [0.994, 1.002] | 7,234 |
| Intervallo wall della telemetria | ms | 13,763 → 13,890 | 1.010× [0.994, 1.017] | 17,071 → 17,131 | 1.005× [1.002, 1.015] | 14,040 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 17,766 → 18,018 | 1.014× [1.004, 1.061] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.028,62 → 1.011,68 | 0.984× [0.947, 0.989] | 837,89 → 820,11 | 0.995× [0.978, 1.003] | 897,02 |
| JOIN e aggregazione · frequenza di servizio | op/s | 368,73 → 358,07 | 0.971× [0.947, 0.979] | 342,93 → 341,59 | 0.996× [0.976, 1.002] | 545,67 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 376,77 → 370,76 | 0.981× [0.971, 0.985] | 351,51 → 346,29 | 0.987× [0.985, 0.991] | 407,80 |
| Commit in preparazione | ms | 15,737 → 16,656 | 1.056× [0.961, 1.075] | 14,883 → 16,428 | 1.104× [0.615, 1.194] | 8,283 |
| Caricamento in preparazione | ms | 3,782 → 3,705 | 0.988× [0.959, 0.993] | 3,644 → 3,683 | 1.011× [0.994, 1.096] | 4,780 |
| Preparazione | ms | 61,039 → 63,540 | 1.010× [0.981, 1.047] | 79,559 → 80,812 | 1.029× [0.912, 1.039] | 31,573 |
| Apertura e schema in preparazione | ms | 41,635 → 43,052 | 0.994× [0.991, 1.042] | 42,361 → 42,608 | 1.002× [0.984, 1.030] | 18,859 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 15.789,49 → 14.691,22 | 0.881× [0.846, 0.942] | 11.030,71 → 10.255,87 | 0.925× [0.894, 0.960] | 40.686,38 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.723,02 → 11.256,37 | 0.960× [0.959, 0.969] | 9.051,48 → 8.785,58 | 0.975× [0.947, 0.975] | 9.805,41 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,931 → 0,952 | 1.022× [1.019, 1.064] | 1,172 → 1,175 | 1.002× [0.996, 1.003] | 1,086 |
| Scansione completa · minimo dei campioni | ms | 0,926 → 0,942 | 1.018× [1.013, 1.026] | 1,163 → 1,166 | 0.999× [0.992, 1.003] | 1,083 |
| Scansione completa · massimo dei campioni | ms | 1,235 → 1,250 | 1.012× [0.986, 1.044] | 1,389 → 1,494 | 1.038× [0.995, 1.124] | 1,308 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,704 → 2,775 | 1.027× [1.020, 1.064] | 2,893 → 2,909 | 1.008× [1.000, 1.026] | 1,829 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,672 → 2,673 | 1.021× [1.000, 1.050] | 2,850 → 2,871 | 1.007× [0.985, 1.036] | 1,817 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,821 → 2,914 | 1.031× [1.030, 1.033] | 3,027 → 3,060 | 1.011× [0.960, 1.024] | 1,865 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,644 → 2,694 | 1.025× [1.017, 1.039] | 2,817 → 2,874 | 1.020× [1.018, 1.022] | 2,434 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,589 → 2,639 | 1.007× [0.997, 1.032] | 2,781 → 2,806 | 1.002× [1.001, 1.009] | 2,422 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,753 → 2,800 | 1.014× [1.001, 1.031] | 2,982 → 2,998 | 1.002× [1.000, 1.026] | 2,565 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 52,480 → 59,896 | 1.141× [1.124, 1.264] | 77,354 → 82,916 | 1.059× [1.042, 1.080] | 21,563 |
| JOIN di tre tabelle · minimo dei campioni | µs | 47,333 → 50,083 | 1.058× [1.050, 1.074] | 74,125 → 77,209 | 1.042× [0.984, 1.085] | 17 |
| JOIN di tre tabelle · massimo dei campioni | µs | 118,250 → 118,125 | 0.993× [0.933, 1.101] | 169,584 → 167,375 | 0.987× [0.945, 1.064] | 42,541 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 82,042 → 86,938 | 1.054× [1.017, 1.060] | 108,292 → 109,854 | 1.014× [1.014, 1.036] | 96,396 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,792 → 81,500 | 1.009× [0.995, 1.027] | 106,208 → 108,125 | 1.013× [1.010, 1.036] | 91,875 |
| Funzione finestra di rango · massimo dei campioni | µs | 99,917 → 102,167 | 1.057× [1.023, 1.111] | 123,250 → 127,875 | 1.045× [1.010, 1.092] | 137,708 |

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
| Potenza media attribuita | W | 1,4049 → 1,4022 | 0.994× [0.985, 0.998] | 1,3693 → 1,3578 | 0.995× [0.978, 0.999] | 1,1383 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [1.000, 1.000] | 16 → 16 | 1.000× [1.000, 1.000] | 0 |
| CPU di sistema | ms | 11,041 → 11,488 | 1.040× [1.029, 1.069] | 11,784 → 11,977 | 1.016× [0.989, 1.043] | 0,418 |
| CPU totale | ms | 56,458 → 57,340 | 1.019× [1.016, 1.026] | 61,470 → 62,057 | 1.009× [0.996, 1.029] | 49,070 |
| CPU utente | ms | 45,270 → 45,831 | 1.014× [1.012, 1.017] | 49,686 → 50,100 | 1.007× [0.997, 1.026] | 48,639 |
| Occupazione CPU del processo | % | 98,83 → 98,81 | 1.000× [0.998, 1.000] | 98,91 → 98,91 | 1.000× [1.000, 1.001] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,719 → 11,766 | 1.004× [0.991, 1.018] | 12 → 11,922 | 0.996× [0.993, 1.001] | 9,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,008 → 34,466 | 0.982× [0.972, 0.985] | 32,165 → 31,877 | 0.992× [0.971, 1.004] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 79,971 → 81,012 | 1.013× [1.013, 1.014] | 85,604 → 85,401 | 1.003× [0.995, 1.007] | 56,027 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 134 → 135 | 1.007× [0.942, 1.030] | 137 → 130 | 0.970× [0.935, 1.000] | 164 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,719 → 11,766 | 1.004× [0.991, 1.018] | 12 → 11,922 | 0.996× [0.993, 1.001] | 9,344 |
| Intervallo wall della telemetria | ms | 57,131 → 58,028 | 1.019× [1.016, 1.029] | 62,179 → 62,742 | 1.008× [0.996, 1.029] | 49,061 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 70,215 → 70,182 | 1.000× [0.960, 1.026] | 0 |
| Scansione completa · frequenza di servizio | op/s | 99,60 → 94,67 | 0.943× [0.931, 1.024] | 76,65 → 76,63 | 1.000× [0.966, 1.028] | 89,08 |
| JOIN e aggregazione · frequenza di servizio | op/s | 48,40 → 46,28 | 0.956× [0.946, 0.969] | 42,88 → 42,91 | 0.996× [0.950, 1.064] | 42,03 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,84 → 43,52 | 0.993× [0.978, 1.016] | 39,49 → 39,75 | 1.006× [0.985, 1.034] | 29,55 |
| Commit in preparazione | ms | 49,543 → 50,759 | 1.061× [0.884, 1.088] | 52,408 → 53,412 | 1.017× [0.996, 1.070] | 14,477 |
| Caricamento in preparazione | ms | 21,548 → 22,048 | 1.026× [0.949, 1.035] | 21,698 → 21,941 | 1.011× [1.003, 1.011] | 49,062 |
| Preparazione | ms | 112,818 → 114,493 | 1.041× [0.895, 1.060] | 188,162 → 188,990 | 1.004× [0.994, 1.006] | 81,072 |
| Apertura e schema in preparazione | ms | 41,780 → 41,430 | 0.993× [0.880, 1.071] | 42,075 → 41,771 | 0.983× [0.951, 0.996] | 17,053 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.786,52 → 9.592,33 | 0.885× [0.873, 0.986] | 6.983,52 → 6.805,92 | 0.972× [0.885, 1.135] | 21.958,07 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.163,74 → 10.137,98 | 0.997× [0.976, 1.040] | 7.971,64 → 8.002,67 | 0.999× [0.993, 1.036] | 7.819,28 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,158 → 10,768 | 1.060× [0.991, 1.084] | 13,107 → 13,154 | 0.993× [0.951, 1.066] | 10,652 |
| Scansione completa · minimo dei campioni | ms | 9,241 → 9,531 | 1.033× [1.008, 1.040] | 11,978 → 12,126 | 1.010× [0.972, 1.048] | 10,564 |
| Scansione completa · massimo dei campioni | ms | 10,722 → 11,325 | 1.078× [0.937, 1.103] | 13,938 → 13,882 | 0.996× [0.993, 0.999] | 12,301 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,603 → 21,607 | 1.049× [1.022, 1.060] | 23,280 → 23,387 | 1.024× [0.927, 1.054] | 23,696 |
| JOIN e aggregazione · minimo dei campioni | ms | 20,151 → 21,240 | 1.051× [1.044, 1.062] | 23,051 → 22,437 | 0.973× [0.932, 1.040] | 23,574 |
| JOIN e aggregazione · massimo dei campioni | ms | 21,028 → 21,896 | 1.045× [1.013, 1.060] | 23,634 → 23,604 | 1.015× [0.961, 1.063] | 23,997 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,818 → 23,215 | 1.017× [0.988, 1.028] | 25,538 → 25,359 | 0.994× [0.951, 1.032] | 33,775 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,248 → 21,983 | 0.987× [0.982, 0.995] | 24,518 → 24,178 | 0.986× [0.977, 1.014] | 33,425 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,361 → 23,862 | 1.021× [0.979, 1.042] | 26,021 → 25,912 | 1.000× [0.975, 1.001] | 34,424 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 77,708 → 90,500 | 1.165× [1.120, 1.271] | 115,958 → 118,208 | 0.995× [0.895, 1.258] | 48,875 |
| JOIN di tre tabelle · minimo dei campioni | µs | 64,291 → 71,625 | 1.083× [1.026, 1.148] | 103,083 → 104,084 | 1.061× [0.833, 1.080] | 38,583 |
| JOIN di tre tabelle · massimo dei campioni | µs | 136,542 → 149,250 | 1.109× [0.908, 1.164] | 205,458 → 204,625 | 1.022× [0.899, 1.094] | 49,166 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 98,250 → 99,250 | 0.960× [0.958, 1.061] | 122,750 → 123,125 | 0.964× [0.963, 1.019] | 131,083 |
| Funzione finestra di rango · minimo dei campioni | µs | 93,375 → 91,083 | 0.978× [0.970, 1.037] | 121,667 → 117,166 | 0.965× [0.963, 0.968] | 114,208 |
| Funzione finestra di rango · massimo dei campioni | µs | 103,042 → 103,958 | 0.980× [0.952, 1.073] | 132,167 → 134,458 | 1.017× [0.969, 1.083] | 140,250 |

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
| Potenza media attribuita | W | 1,4018 → 1,3778 | 0.975× [0.964, 1.008] | 1,3196 → 1,3232 | 1.003× [0.969, 1.040] | 1,3776 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 12 | 1.000× [1.000, 1.000] | 12 → 12 | 1.000× [1.000, 1.167] | 6 |
| CPU di sistema | ms | 27,997 → 31,507 | 1.139× [0.981, 1.241] | 36,076 → 36,107 | 1.001× [0.890, 1.184] | 13,010 |
| CPU totale | ms | 186,381 → 191,480 | 1.040× [1.000, 1.049] | 211,951 → 211,450 | 1.002× [0.957, 1.036] | 233,369 |
| CPU utente | ms | 158,384 → 160,568 | 1.018× [1.004, 1.022] | 175,875 → 175,166 | 1.002× [0.971, 1.009] | 220,359 |
| Occupazione CPU del processo | % | 98,91 → 98,85 | 0.999× [0.999, 1.000] | 98,72 → 98,79 | 1.001× [0.998, 1.003] | 99,33 |
| RSS corrente a fine telemetria | MiB | 36,281 → 36,312 | 1.003× [0.999, 1.003] | 36,516 → 36,719 | 1.006× [1.006, 1.006] | 26,562 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 47,948 → 46,639 | 0.961× [0.954, 0.999] | 42,082 → 42,155 | 0.999× [0.963, 1.048] | 20,350 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 264,153 → 267,894 | 1.011× [1.009, 1.014] | 283,326 → 283,387 | 1.004× [0.993, 1.006] | 323,575 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.725 → 1.719 | 1.001× [0.995, 1.001] | 1.715 → 1.720 | 1.003× [1.001, 1.005] | 1.174 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,203 → 37,297 | 1.003× [1.000, 1.003] | 37,422 → 37,547 | 1.004× [1.003, 1.004] | 26,562 |
| Intervallo wall della telemetria | ms | 188,437 → 193,725 | 1.041× [1.001, 1.049] | 214,702 → 214,333 | 1.001× [0.954, 1.038] | 234,951 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,828 → 11,917 | 1.008× [0.988, 1.071] | 0 |
| Commit in preparazione | ms | 13,224 → 11,230 | 0.849× [0.802, 1.123] | 14,818 → 13,313 | 0.899× [0.898, 0.968] | 9,842 |
| Caricamento in preparazione | ms | 2,570 → 2,158 | 0.976× [0.835, 1.121] | 2,211 → 1,926 | 0.871× [0.841, 1.172] | 1,450 |
| Preparazione | ms | 35,706 → 35,355 | 0.926× [0.926, 1.172] | 48,574 → 48,680 | 1.003× [0.975, 1.010] | 21,158 |
| Apertura e schema in preparazione | ms | 20,513 → 22,276 | 1.013× [0.970, 1.210] | 20,830 → 20,737 | 1.021× [0.991, 1.115] | 10,062 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.187,44 → 9.522,75 | 1.000× [0.995, 1.036] | 9.126,34 → 9.415,68 | 1.030× [1.012, 1.032] | 16.994,42 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.338,58 → 5.349,61 | 0.990× [0.982, 1.002] | 5.267,78 → 5.339,72 | 1.012× [0.977, 1.038] | 8.626,55 |
| Chiave TEXT presente · frequenza di servizio | op/s | 55.074,93 → 56.465,18 | 1.025× [1.019, 1.027] | 53.254,03 → 56.506,53 | 1.039× [0.989, 1.061] | 165.825,38 |
| Chiave TEXT assente · frequenza di servizio | op/s | 260.469,57 → 291.300,60 | 1.023× [1.002, 1.174] | 270.206,74 → 300.978,18 | 1.132× [0.887, 1.140] | 231.171,65 |
| Intervallo TEXT · frequenza di servizio | op/s | 21.805,50 → 22.961,48 | 1.024× [0.998, 1.053] | 22.156,78 → 22.612,06 | 1.021× [0.979, 1.045] | 60.998,89 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 88,53 → 88,27 | 0.979× [0.975, 1.003] | 88,94 → 89,31 | 1.009× [0.963, 1.015] | 90,76 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 383,97 → 367,64 | 0.914× [0.901, 1.005] | 382,50 → 371,28 | 0.971× [0.952, 1.063] | 56.113,07 |
| UPDATE TEXT · frequenza di servizio | op/s | 72,34 → 70,47 | 0.981× [0.963, 0.986] | 73,04 → 71,99 | 1.003× [0.965, 1.019] | 90,61 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 102,896 → 102,875 | 1.002× [0.999, 1.010] | 103,354 → 102,417 | 0.991× [0.991, 0.995] | 58,292 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 124,208 → 119,792 | 1.001× [0.964, 1.014] | 127,833 → 119,500 | 0.931× [0.834, 1.078] | 64,334 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 146,708 → 126,041 | 1.009× [0.760, 1.017] | 148,333 → 126,125 | 0.851× [0.843, 0.991] | 68,125 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 101,917 → 102 | 1.001× [1.001, 1.014] | 102,166 → 101,583 | 0.992× [0.991, 0.994] | 53,125 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 160,333 → 136,209 | 0.967× [0.690, 1.005] | 166,042 → 138,500 | 0.870× [0.834, 0.973] | 78,125 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 178,771 → 182,480 | 1.021× [1.014, 1.027] | 179,188 → 180,270 | 1.011× [0.986, 1.026] | 114,375 |
| LIKE TEXT non indicizzato · P95 | µs | 216,750 → 216,959 | 1.007× [1.001, 1.019] | 220,333 → 217,792 | 0.978× [0.855, 1.072] | 122,333 |
| LIKE TEXT non indicizzato · P99 | µs | 271,708 → 229,917 | 0.977× [0.833, 1.030] | 271,875 → 229,250 | 0.836× [0.823, 1.091] | 148,125 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 177,334 → 180,708 | 1.026× [1.013, 1.027] | 176,792 → 178,459 | 1.014× [0.989, 1.022] | 110,500 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 289,125 → 276,959 | 0.958× [0.882, 1.072] | 298,250 → 265,666 | 0.887× [0.860, 1.078] | 164,042 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,916 → 15,916 | 0.992× [0.982, 1.010] | 15,875 → 15,792 | 0.995× [0.990, 1.005] | 5,750 |
| Chiave TEXT presente · P95 | µs | 23,125 → 19,625 | 0.985× [0.834, 0.996] | 22,709 → 19,458 | 0.862× [0.844, 1.007] | 6,458 |
| Chiave TEXT presente · P99 | µs | 29,958 → 27,125 | 0.934× [0.904, 0.957] | 31,834 → 29 | 1.101× [0.911, 1.232] | 10,542 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,667 → 15,584 | 0.992× [0.987, 1.005] | 15,583 → 15,542 | 0.997× [0.995, 1.011] | 5,375 |
| Chiave TEXT presente · massimo dei campioni | µs | 147,833 → 130,791 | 0.885× [0.858, 0.951] | 202 → 133,167 | 0.820× [0.659, 0.987] | 27,625 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,417 → 1,438 | 1.000× [0.970, 1.045] | 1,375 → 1,334 | 0.970× [0.969, 1.000] | 4,208 |
| Chiave TEXT assente · P95 | µs | 2,125 → 1,792 | 0.973× [0.843, 1.000] | 2 → 1,750 | 0.851× [0.764, 1.333] | 4,583 |
| Chiave TEXT assente · P99 | µs | 5,125 → 5,583 | 1.101× [0.439, 1.425] | 4,791 → 2,542 | 0.845× [0.531, 1.454] | 5,625 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,291 → 1,292 | 1.000× [0.968, 1.001] | 1,250 → 1,250 | 1.034× [1.000, 1.066] | 4,083 |
| Chiave TEXT assente · massimo dei campioni | µs | 225,417 → 193,334 | 1.000× [0.756, 1.001] | 228,416 → 193,333 | 0.845× [0.834, 1.173] | 9,125 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40,584 → 40,020 | 0.983× [0.976, 0.999] | 40,459 → 39,979 | 0.988× [0.936, 0.993] | 15,937 |
| Intervallo TEXT · P95 | µs | 59 → 53,583 | 0.982× [0.908, 1.006] | 59,833 → 57,875 | 0.881× [0.858, 1.131] | 17,500 |
| Intervallo TEXT · P99 | µs | 73,209 → 63,792 | 0.989× [0.844, 1.005] | 68,917 → 59,209 | 0.925× [0.835, 1.126] | 24,334 |
| Intervallo TEXT · minimo dei campioni | µs | 39,458 → 38,875 | 0.982× [0.978, 0.999] | 39,291 → 38,791 | 0.987× [0.986, 0.991] | 15,042 |
| Intervallo TEXT · massimo dei campioni | µs | 88,417 → 71,625 | 0.975× [0.513, 0.992] | 81,792 → 77,917 | 0.953× [0.840, 1.078] | 33,625 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 13,893 → 13,906 | 1.000× [0.998, 1.004] | 13,846 → 13,872 | 0.997× [0.989, 1.068] | 10,974 |
| UPDATE TEXT · P95 | ms | 15,859 → 16,839 | 1.062× [1.017, 1.115] | 15,779 → 15,809 | 1.002× [0.985, 1.004] | 11,899 |
| UPDATE TEXT · P99 | ms | 17,726 → 18,748 | 1.001× [0.992, 1.169] | 16,799 → 17,708 | 0.998× [0.991, 1.099] | 12,950 |
| UPDATE TEXT · minimo dei campioni | ms | 10,850 → 11,644 | 1.003× [1.002, 1.073] | 11,009 → 10,943 | 0.997× [0.901, 1.004] | 9,894 |
| UPDATE TEXT · massimo dei campioni | ms | 17,727 → 20,645 | 1.130× [1.031, 2.311] | 16,960 → 20,942 | 1.255× [1.172, 1.284] | 14,972 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 11,197 → 11,386 | 0.992× [0.976, 1.031] | 11,354 → 11,186 | 0.983× [0.983, 1.047] | 10,953 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 12,879 → 12,709 | 0.998× [0.987, 1.004] | 12,561 → 12,554 | 0.999× [0.991, 1.013] | 11,882 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 12,986 → 13,461 | 0.999× [0.868, 1.095] | 13,056 → 13,487 | 1.056× [0.997, 1.141] | 12,929 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 9,129 → 8,420 | 0.956× [0.846, 0.998] | 9,115 → 8,372 | 0.978× [0.820, 0.999] | 9,876 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,083 → 18,431 | 1.409× [1.051, 2.995] | 13,506 → 17,755 | 1.389× [1.285, 1.389] | 14,947 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,478 → 2,521 | 1.035× [0.969, 1.110] | 2,458 → 2,485 | 1.011× [0.929, 1.040] | 0,017 |
| UPDATE TEXT, esecuzione · P95 | ms | 4,657 → 4,824 | 1.035× [1.005, 1.036] | 4,575 → 4,626 | 1.050× [0.951, 1.098] | 0,027 |
| UPDATE TEXT, esecuzione · P99 | ms | 5,330 → 5,286 | 0.992× [0.959, 1.075] | 5,204 → 5,179 | 1.016× [0.995, 1.027] | 0,036 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,520 → 1,517 | 1.004× [0.998, 1.004] | 1,500 → 1,509 | 1.013× [0.975, 1.021] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,555 → 5,656 | 1.016× [1.005, 1.458] | 5,420 → 5,428 | 1.006× [0.964, 1.094] | 0,048 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,656 → 10,562 | 0.983× [0.974, 1.000] | 11,047 → 10,859 | 0.983× [0.983, 1.000] | 0,266 |
| File principale | MiB | 9,844 → 9,844 | 1.000× [1.000, 1.000] | 10,141 → 10,141 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 3,056 | 1.000× [1.000, 1.000] | 3,012 → 3,012 | 1.000× [1.000, 1.000] | 14,113 |
| Potenza media attribuita | W | 0,1374 → 0,1221 | 0.851× [0.836, 1.037] | 0,1442 → 0,1265 | 0.881× [0.877, 1.056] | 0,0356 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.423 → 1.428 | 1.003× [1.001, 1.006] | 1.434 → 1.432 | 0.997× [0.997, 0.999] | 1.232 |
| CPU di sistema | ms | 183,906 → 193,551 | 1.111× [0.956, 1.138] | 183,972 → 196,614 | 1.069× [0.930, 1.074] | 50,483 |
| CPU totale | ms | 384,161 → 400,587 | 1.077× [0.986, 1.104] | 387,888 → 402,217 | 1.037× [0.943, 1.046] | 83,060 |
| CPU utente | ms | 200,255 → 211,492 | 1.046× [1.015, 1.073] | 203,916 → 205,603 | 1.008× [0.956, 1.021] | 32,553 |
| Occupazione CPU del processo | % | 27,10 → 27,37 | 1.063× [0.969, 1.063] | 27,85 → 27,90 | 1.002× [0.961, 1.050] | 7,29 |
| RSS corrente a fine telemetria | MiB | 9,969 → 10 | 1.000× [1.000, 1.009] | 10,062 → 10,094 | 1.003× [0.997, 1.006] | 7,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 30,078 | 1.000× [1.000, 1.000] | 30,547 → 30,547 | 1.000× [1.000, 1.000] | 2,922 |
| Velocità di scrittura attribuita | MiB/s | 20,941 → 20,421 | 0.982× [0.962, 0.988] | 21,483 → 21,186 | 1.003× [0.966, 1.019] | 2,577 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 194,786 → 177,647 | 0.869× [0.862, 1.056] | 200,901 → 182,408 | 0.908× [0.878, 1.036] | 40,772 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 96 → 91 | 0.929× [0.885, 1.074] | 98 → 99 | 1.010× [0.892, 1.072] | 40 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,969 → 10 | 1.000× [1.000, 1.009] | 10,062 → 10,094 | 1.003× [0.997, 1.006] | 7,812 |
| Intervallo wall della telemetria | s | 1,436 → 1,473 | 1.018× [1.013, 1.039] | 1,422 → 1,442 | 0.997× [0.981, 1.035] | 1,134 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,510 → 12,339 | 0.996× [0.910, 1.084] | 0 |
| Commit in preparazione | ms | 25,646 → 24,695 | 0.973× [0.943, 0.993] | 26,037 → 23,606 | 0.905× [0.902, 0.927] | 15,901 |
| Caricamento in preparazione | ms | 12,186 → 11,923 | 0.978× [0.869, 0.983] | 12,431 → 12,027 | 0.968× [0.958, 0.986] | 11,395 |
| Preparazione | ms | 59,317 → 57,604 | 0.966× [0.947, 0.981] | 70,717 → 68,020 | 0.963× [0.930, 0.981] | 37,068 |
| Apertura e schema in preparazione | ms | 21,272 → 20,718 | 0.953× [0.942, 1.028] | 20,621 → 20,052 | 0.972× [0.914, 1.085] | 9,984 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.058,05 → 1.051,62 | 0.994× [0.987, 1.000] | 1.055,46 → 1.056,77 | 1.002× [0.999, 1.004] | 1.987,37 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 580,11 → 574,68 | 0.996× [0.965, 0.996] | 587,95 → 576,36 | 0.980× [0.976, 1.021] | 1.020,84 |
| Chiave TEXT presente · frequenza di servizio | op/s | 33.211,01 → 32.338,60 | 1.014× [0.966, 1.042] | 33.845,82 → 34.032,88 | 1.006× [0.980, 1.013] | 112.569,51 |
| Chiave TEXT assente · frequenza di servizio | op/s | 14.781,04 → 15.091,46 | 1.016× [1.002, 1.117] | 14.355,79 → 14.633,25 | 1.019× [0.995, 1.022] | 202.107,99 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.102,40 → 22.105,53 | 0.998× [0.984, 1.000] | 22.009,17 → 22.380,70 | 1.017× [0.985, 1.028] | 53.709,01 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 78,14 → 77,60 | 0.993× [0.978, 1.001] | 75,93 → 78,30 | 1.039× [0.974, 1.044] | 90,11 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 91,23 → 90,83 | 0.994× [0.992, 1.029] | 90,78 → 91,42 | 1.020× [0.986, 1.034] | 114.805,29 |
| UPDATE TEXT · frequenza di servizio | op/s | 42,09 → 41,85 | 0.998× [0.984, 1.010] | 41,35 → 42,05 | 1.017× [1.002, 1.030] | 90,04 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 943,562 → 948,021 | 1.004× [1.002, 1.010] | 944,312 → 942,458 | 0.999× [0.996, 1.001] | 507,916 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 957,625 → 967,209 | 1.010× [0.979, 1.017] | 962,709 → 958,959 | 0.997× [0.982, 1.001] | 523,666 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 938,083 → 940,500 | 1.003× [1.002, 1.008] | 937,208 → 935,750 | 1.000× [0.998, 1.000] | 445,875 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 973,583 → 974,500 | 1.007× [0.978, 1.083] | 986,084 → 995,625 | 1.007× [0.997, 1.015] | 606,208 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,713 → 1,736 | 1.007× [1.000, 1.039] | 1,688 → 1,726 | 1.022× [0.982, 1.022] | 0,973 |
| LIKE TEXT non indicizzato · P95 | ms | 1,759 → 1,777 | 1.011× [1.002, 1.041] | 1,734 → 1,776 | 1.026× [0.958, 1.029] | 1,001 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,694 → 1,709 | 1.004× [0.996, 1.033] | 1,674 → 1,713 | 1.020× [0.983, 1.024] | 0,954 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,872 → 1,899 | 1.014× [0.996, 1.034] | 1,857 → 1,867 | 1.009× [0.974, 1.017] | 1,112 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 25,292 → 25,021 | 0.998× [0.971, 0.998] | 25,062 → 25,271 | 1.007× [0.986, 1.024] | 7,312 |
| Chiave TEXT presente · P95 | µs | 31,250 → 35,125 | 1.072× [0.841, 1.250] | 29,791 → 31,458 | 1.043× [0.959, 1.169] | 10,500 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,834 → 16,583 | 1.023× [0.914, 1.042] | 16,583 → 16,583 | 0.995× [0.993, 1.008] | 6,708 |
| Chiave TEXT presente · massimo dei campioni | µs | 134,333 → 131,709 | 0.964× [0.823, 1.026] | 122,791 → 121,333 | 1.006× [0.919, 1.008] | 35,209 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,646 → 1,750 | 1.064× [0.977, 1.067] | 1,625 → 1,646 | 1.000× [0.988, 1.051] | 4,625 |
| Chiave TEXT assente · P95 | µs | 8,333 → 7,500 | 1.042× [0.900, 1.050] | 7,917 → 8,291 | 1.047× [0.980, 1.291] | 5,833 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,542 | 1.055× [1.001, 1.057] | 1,500 → 1,458 | 0.946× [0.917, 1.118] | 4,416 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,315 → 1,286 | 0.983× [0.890, 0.991] | 1,355 → 1,325 | 0.978× [0.975, 1.005] | 0,010 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,126 → 43,896 | 1.046× [0.991, 1.056] | 42,437 → 41,354 | 0.971× [0.965, 1.000] | 17,667 |
| Intervallo TEXT · P95 | µs | 58,958 → 59,875 | 1.014× [1.006, 1.024] | 58,959 → 58 | 0.991× [0.950, 1.011] | 21,167 |
| Intervallo TEXT · minimo dei campioni | µs | 27,042 → 27,458 | 1.015× [1.000, 1.018] | 27,334 → 27,042 | 0.986× [0.976, 1.000] | 15 |
| Intervallo TEXT · massimo dei campioni | µs | 75,334 → 73,042 | 0.983× [0.970, 0.985] | 74,625 → 71,208 | 0.971× [0.944, 1.098] | 35,541 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 23,921 → 23,950 | 1.000× [0.996, 1.002] | 23,842 → 22,995 | 0.963× [0.962, 0.986] | 10,987 |
| UPDATE TEXT · P95 | ms | 24,937 → 24,953 | 1.001× [1.000, 1.009] | 24,949 → 24,804 | 0.993× [0.961, 0.997] | 11,886 |
| UPDATE TEXT · minimo dei campioni | ms | 22,009 → 22,024 | 0.965× [0.957, 1.001] | 20,931 → 20,948 | 1.001× [0.997, 1.003] | 10,296 |
| UPDATE TEXT · massimo dei campioni | ms | 24,966 → 24,969 | 0.997× [0.926, 1.189] | 35,892 → 34,942 | 1.000× [0.973, 1.001] | 13,905 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,925 → 12,979 | 1.007× [0.999, 1.013] | 12,797 → 12,226 | 0.955× [0.912, 1.027] | 10,975 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,917 → 13,686 | 0.997× [0.983, 1.018] | 13,955 → 13,648 | 0.979× [0.950, 0.993] | 11,876 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,134 → 11,082 | 0.935× [0.932, 0.995] | 10,148 → 10,092 | 1.015× [0.994, 1.050] | 10,284 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,976 → 13,697 | 1.033× [0.852, 1.341] | 24,009 → 24,079 | 0.999× [0.996, 1.006] | 13,888 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,955 → 10,928 | 0.999× [0.982, 1.004] | 11,037 → 10,904 | 0.977× [0.961, 1.016] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,057 → 11,422 | 1.033× [0.977, 1.043] | 11,171 → 11,165 | 0.991× [0.943, 0.999] | 0,018 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,840 → 10,633 | 0.988× [0.950, 0.996] | 10,719 → 10,711 | 0.999× [0.959, 1.031] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,291 → 11,426 | 1.012× [0.981, 1.027] | 11,192 → 11,386 | 1.019× [0.940, 1.029] | 0,019 |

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
| Potenza media attribuita | W | 0,7007 → 0,6953 | 0.999× [0.987, 1.001] | 0,7143 → 0,7237 | 1.013× [0.993, 1.018] | 0,2124 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 343 → 345 | 1.003× [1.000, 1.023] | 350 → 348 | 0.989× [0.986, 1.000] | 246 |
| CPU di sistema | ms | 65,519 → 63,695 | 0.961× [0.960, 1.031] | 66,400 → 68,130 | 1.029× [0.978, 1.030] | 6,341 |
| CPU totale | ms | 302,684 → 303,719 | 1.005× [0.985, 1.006] | 313,780 → 312,904 | 0.987× [0.971, 1.011] | 52,366 |
| CPU utente | ms | 237,221 → 237,126 | 1.000× [0.991, 1.017] | 245,405 → 244,509 | 0.990× [0.955, 1.006] | 46,025 |
| Occupazione CPU del processo | % | 55,38 → 55,26 | 0.992× [0.990, 1.002] | 56,57 → 57,26 | 1.012× [0.974, 1.025] | 19,33 |
| RSS corrente a fine telemetria | MiB | 18,047 → 18,203 | 1.007× [1.002, 1.019] | 18,297 → 18,375 | 1.003× [0.996, 1.011] | 12,891 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,570 | 1.000× [1.000, 1.000] | 43,480 → 43,480 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 70,563 → 70,176 | 0.997× [0.985, 1.005] | 78,388 → 79,437 | 1.013× [1.004, 1.025] | 2,038 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 381,774 → 382,163 | 1.001× [0.996, 1.002] | 396,198 → 394,546 | 0.993× [0.990, 1.000] | 56,988 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 222 → 232 | 1.050× [1.013, 1.059] | 232 → 231 | 0.996× [0.962, 1.087] | 228 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,047 → 18,203 | 1.007× [1.002, 1.019] | 18,297 → 18,375 | 1.003× [0.996, 1.011] | 12,891 |
| Intervallo wall della telemetria | ms | 546,605 → 549,622 | 1.003× [0.995, 1.015] | 554,686 → 547,355 | 0.987× [0.975, 0.996] | 268,372 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 90,462 → 91,061 | 1.007× [1.007, 1.007] | 91,864 → 92,216 | 1.004× [1.004, 1.004] | 77,600 |
| Consolidamento | ms | 0 → 0 | — | 11,421 → 18,459 | 1.616× [1.616, 1.616] | 0 |
| Caricamento SQL | ms | 34,125 → 28,492 | 0.835× [0.835, 0.835] | 28,727 → 28,330 | 0.986× [0.986, 0.986] | 106,934 |
| Durata totale del caricamento | ms | 145,577 → 136,631 | 0.939× [0.939, 0.939] | 152,243 → 158,540 | 1.041× [1.041, 1.041] | 194,275 |
| Lettura del payload logico | GiB/s | 2,364 → 2,435 | 1.030× [1.030, 1.030] | 2,426 → 2,288 | 0.943× [0.943, 0.943] | 2,423 |
| Lettura logica con aperture e verifica | GiB/s | 1,913 → 1,960 | 1.025× [1.025, 1.025] | 1,938 → 1,845 | 0.952× [0.952, 0.952] | 1,876 |
| Scansione e materializzazione | ms | 13,222 → 12,833 | 0.971× [0.971, 0.971] | 12,882 → 13,661 | 1.061× [1.061, 1.061] | 12,899 |
| Aperture durante scansione | µs | 369,625 → 326,667 | 0.884× [0.884, 0.884] | 296,584 → 378,542 | 1.276× [1.276, 1.276] | 622,250 |
| Durata totale della scansione | ms | 16,334 → 15,940 | 0.976× [0.976, 0.976] | 16,127 → 16,935 | 1.050× [1.050, 1.050] | 16,658 |
| Preparazione | ms | 20,863 → 17,009 | 0.815× [0.815, 0.815] | 20,158 → 19,464 | 0.966× [0.966, 0.966] | 9,253 |
| Verifica dei risultati | ms | 2,658 → 2,704 | 1.017× [1.017, 1.017] | 2,864 → 2,818 | 0.984× [0.984, 0.984] | 2,687 |
| Durata totale del carico | ms | 161,911 → 152,571 | 0.942× [0.942, 0.942] | 168,370 → 175,475 | 1.042× [1.042, 1.042] | 210,933 |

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
| Potenza media attribuita | W | 0,4864 → 0,5882 | 1.209× [1.209, 1.209] | 0,5345 → 0,5092 | 0.953× [0.953, 0.953] | 1,1185 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 55 → 49 | 0.891× [0.891, 0.891] | 61 → 65 | 1.066× [1.066, 1.066] | 27 |
| CPU totale per riga logica del carico | ns/riga | 491.097,66 → 456.445,31 | 0.929× [0.929, 0.929] | 462.390,62 → 465.421,88 | 1.007× [1.007, 1.007] | 743.503,91 |
| CPU di sistema | ms | 81,286 → 73,982 | 0.910× [0.910, 0.910] | 75,088 → 75,934 | 1.011× [1.011, 1.011] | 166,722 |
| CPU totale | ms | 125,721 → 116,850 | 0.929× [0.929, 0.929] | 118,372 → 119,148 | 1.007× [1.007, 1.007] | 190,337 |
| CPU utente | ms | 44,435 → 42,868 | 0.965× [0.965, 0.965] | 43,284 → 43,214 | 0.998× [0.998, 0.998] | 23,615 |
| Occupazione CPU del processo | % | 77,65 → 76,59 | 0.986× [0.986, 0.986] | 70,30 → 67,90 | 0.966× [0.966, 0.966] | 90,24 |
| RSS corrente a fine telemetria | MiB | 56,484 → 55,562 | 0.984× [0.984, 0.984] | 55,656 → 55,609 | 0.999× [0.999, 0.999] | 45,266 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,512 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 867,326 → 920,423 | 1.061× [1.061, 1.061] | 834,541 → 800,751 | 0.960× [0.960, 0.960] | 308,785 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,520 → 2,872 | 1.140× [1.140, 1.140] | 2,880 → 2,859 | 0.993× [0.993, 0.993] | 7,550 |
| Energia attribuita | mJ | 78,751 → 89,744 | 1.140× [1.140, 1.140] | 89,998 → 89,357 | 0.993× [0.993, 0.993] | 235,938 |
| Energia attribuita per riga logica del carico | nJ/riga | 307.619,22 → 350.563,04 | 1.140× [1.140, 1.140] | 351.553,85 → 349.051,70 | 0.993× [0.993, 0.993] | 921.631,81 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.272 → 3.212 | 0.982× [0.982, 0.982] | 3.219 → 3.216 | 0.999× [0.999, 0.999] | 2.564 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 56,484 → 55,562 | 0.984× [0.984, 0.984] | 55,656 → 55,609 | 0.999× [0.999, 0.999] | 45,281 |
| Intervallo wall della telemetria | ms | 161,911 → 152,571 | 0.942× [0.942, 0.942] | 168,370 → 175,475 | 1.042× [1.042, 1.042] | 210,933 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 2,873 → 4,053 | 1.410× [1.410, 1.410] | 5,686 → 5,731 | 1.008× [1.008, 1.008] | 3,001 |
| Consolidamento | ms | 0 → 0 | — | 494,790 → 501,855 | 1.014× [1.014, 1.014] | 0 |
| Caricamento SQL | s | 0,888 → 0,923 | 1.039× [1.039, 1.039] | 0,892 → 0,896 | 1.004× [1.004, 1.004] | 3,319 |
| Durata totale del caricamento | s | 4,408 → 5,661 | 1.284× [1.284, 1.284] | 7,782 → 7,840 | 1.007× [1.007, 1.007] | 6,655 |
| Lettura del payload logico | GiB/s | 2,759 → 3,082 | 1.117× [1.117, 1.117] | 3,190 → 3,206 | 1.005× [1.005, 1.005] | 3,192 |
| Lettura logica con aperture e verifica | GiB/s | 2,076 → 2,342 | 1.128× [1.128, 1.128] | 2,439 → 2,452 | 1.006× [1.006, 1.006] | 2,344 |
| Scansione e materializzazione | ms | 362,417 → 324,452 | 0.895× [0.895, 0.895] | 313,434 → 311,904 | 0.995× [0.995, 0.995] | 313,275 |
| Aperture durante scansione | ms | 10,777 → 8,743 | 0.811× [0.811, 0.811] | 9,079 → 8,830 | 0.973× [0.973, 0.973] | 17,119 |
| Durata totale della scansione | ms | 481,637 → 427,000 | 0.887× [0.887, 0.887] | 410,081 → 407,754 | 0.994× [0.994, 0.994] | 426,607 |
| Preparazione | ms | 643,839 → 683,200 | 1.061× [1.061, 1.061] | 706,788 → 709,248 | 1.003× [1.003, 1.003] | 319,027 |
| Verifica dei risultati | ms | 105,603 → 91,166 | 0.863× [0.863, 0.863] | 84,988 → 84,497 | 0.994× [0.994, 0.994] | 83,403 |
| Durata totale del carico | s | 4,890 → 6,088 | 1.245× [1.245, 1.245] | 8,192 → 8,248 | 1.007× [1.007, 1.007] | 7,082 |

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
| Scrittura attribuita per byte del file principale finale | × | 3,873 → 3,877 | 1.001× [1.001, 1.001] | 3,875 → 3,875 | 1.000× [1.000, 1.000] | 2,025 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,384 → 4,388 | 1.001× [1.001, 1.001] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,033 |
| Potenza media attribuita | W | 0,5598 → 0,4520 | 0.807× [0.807, 0.807] | 0,3350 → 0,3316 | 0.990× [0.990, 0.990] | 1,0137 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.789 → 1.640 | 0.917× [0.917, 0.917] | 2.052 → 2.033 | 0.991× [0.991, 0.991] | 1.001 |
| CPU totale per riga logica del carico | ns/riga | 425.812,26 → 434.688,84 | 1.021× [1.021, 1.021] | 424.432,98 → 426.731,69 | 1.005× [1.005, 1.005] | 702.530,76 |
| CPU di sistema | s | 2,129 → 2,219 | 1.042× [1.042, 1.042] | 2,140 → 2,154 | 1.007× [1.007, 1.007] | 5,020 |
| CPU totale | s | 3,488 → 3,561 | 1.021× [1.021, 1.021] | 3,477 → 3,496 | 1.005× [1.005, 1.005] | 5,755 |
| CPU utente | s | 1,359 → 1,342 | 0.987× [0.987, 0.987] | 1,337 → 1,342 | 1.004× [1.004, 1.004] | 0,735 |
| Occupazione CPU del processo | % | 71,34 → 58,49 | 0.820× [0.820, 0.820] | 42,44 → 42,39 | 0.999× [0.999, 0.999] | 81,27 |
| RSS corrente a fine telemetria | MiB | 58,609 → 56,500 | 0.964× [0.964, 0.964] | 56,547 → 56,484 | 0.999× [0.999, 0.999] | 45,703 |
| Byte letti attribuiti dal sistema | KiB | 128 → 8 | 0.062× [0.062, 0.062] | 0 → 0 | — | 88 |
| Velocità di lettura attribuita | KiB/s | 26,178 → 1,314 | 0.050× [0.050, 0.050] | 0 → 0 | — | 12,426 |
| Byte scritti attribuiti dal sistema | GiB | 4,384 → 4,388 | 1.001× [1.001, 1.001] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,033 |
| Velocità di scrittura attribuita | MiB/s | 918,031 → 738,081 | 0.804× [0.804, 0.804] | 548,878 → 545,177 | 0.993× [0.993, 0.993] | 294,029 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,737 → 2,752 | 1.005× [1.005, 1.005] | 2,744 → 2,735 | 0.997× [0.997, 0.997] | 7,179 |
| Energia attribuita | J | 2,737 → 2,752 | 1.005× [1.005, 1.005] | 2,744 → 2,735 | 0.997× [0.997, 0.997] | 7,179 |
| Energia attribuita per riga logica del carico | nJ/riga | 334.146,44 → 335.916,89 | 1.005× [1.005, 1.005] | 334.961,74 → 333.867,32 | 0.997× [0.997, 0.997] | 876.298,04 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.408 → 3.272 | 0.960× [0.960, 0.960] | 3.276 → 3.271 | 0.998× [0.998, 0.998] | 2.874 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 2 | 2.000× [2.000, 2.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 58,609 → 56,500 | 0.964× [0.964, 0.964] | 56,547 → 56,484 | 0.999× [0.999, 0.999] | 45,719 |
| Intervallo wall della telemetria | s | 4,890 → 6,088 | 1.245× [1.245, 1.245] | 8,192 → 8,248 | 1.007× [1.007, 1.007] | 7,082 |

## Testimone nativo delle richieste I/O COW

Le sei esecuzioni del fault engine verificano ogni cella dopo riapertura, la geometria fresca, il predecessore intatto, l’alternanza degli anchor e il WAL ritirato. W indica il WAL e M il file principale. Le richieste software sono misurate indipendentemente dal tempo e dal traffico attribuito dal sistema. [Testimone completo](cow-protocol-witness.json).

| Righe × colonne | Percorso | Pagine fresche | WAL (B) | File principale (B) | Privato (B) | Sync |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 128 × 3 | ordinary | 7 | 11242 | 131072 | 0 | WMW |
| 128 × 3 | cow | 7 | 160 | 131072 | 0 | WMW |
| 100.000 × 30 | ordinary | 1039 | 17048072 | 17039360 | 16785334 | WMW |
| 100.000 × 30 | cow | 1039 | 160 | 17039360 | 16785334 | WMW |
| 1.000.000 × 30 | ordinary | 11411 | 187231848 | 186974208 | 186727840 | WMW |
| 1.000.000 × 30 | cow | 11411 | 160 | 186974208 | 186727840 | WMW |


## Campagne specifiche di group commit e COW

315 osservazioni indipendenti accettate. Le tabelle riportano le mediane dei bracci e la mediana dei rapporti delle osservazioni appaiate. Le latenze per chiamata sono quantili nearest-rank per osservazione, seguiti dalla mediana delle cinque ripetizioni. I rapporti mantengono la direzione candidato/precedente dichiarata nelle intestazioni. I campioni con denominatore zero o indicatore non disponibile non producono un rapporto.

[Identità delle build e ambiente](group-cow-environment.json) · [Comandi eseguiti](group-cow-commands.jsonl)

### Pubblicazioni concorrenti su chiavi disgiunte

Ciascun giro avvia i client nativi sullo stesso snapshot e li sincronizza prima della conferma. Il motore di riferimento usa connessioni durevoli indipendenti e un gate di ammissione al singolo writer, in modo da evitare replay dovuti a busy. La preparazione del riferimento comprende l'attesa del gate. La latenza dalla sottomissione include questa attesa e la maturazione del commit, mentre la misura dal commit riguarda la sola chiamata di conferma. Il tempo completo include il checkpoint finale. La differenza fra generazioni native prima e dopo riapertura misura il raggruppamento effettivamente ottenuto. Le righe di ogni profilo sono verificate integralmente prima della chiusura e dopo la riapertura.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/group-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/group-raw.jsonl)

#### 10.000 righe, 64 aggiornamenti, 1 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,170 | 0,169 | 0,167 | 0,172 | 0,169 | 0,022 | 0,990× | 0,997× | 1,023× | 0,989× | 1,002× | 7,344× |
| Preparazione P95 | ms | 0,197 | 0,200 | 0,194 | 0,204 | 0,195 | 0,037 | 1,012× | 0,968× | 1,017× | 0,997× | 0,958× | 5,414× |
| Preparazione P99 | ms | 80,896 | 80,812 | 81,002 | 80,613 | 80,710 | 0,069 | 0,997× | 0,998× | 0,998× | 0,997× | 1,000× | 1.180,907× |
| Conferma dal commit P50 | ms | 12,780 | 12,770 | 12,771 | 12,837 | 12,832 | 3,974 | 0,997× | 1,002× | 1,005× | 1,005× | 1,004× | 3,229× |
| Conferma dal commit P95 | ms | 13,879 | 14,734 | 13,690 | 13,844 | 13,818 | 4,146 | 1,056× | 0,940× | 0,983× | 0,888× | 1,000× | 3,347× |
| Conferma dal commit P99 | ms | 26,473 | 19,828 | 16,883 | 19,942 | 17,207 | 8,846 | 0,712× | 0,814× | 1,006× | 0,913× | 0,648× | 2,063× |
| Conferma dalla sottomissione P50 | ms | 12,781 | 12,770 | 12,771 | 12,837 | 12,832 | 4,001 | 0,997× | 1,002× | 1,005× | 1,005× | 1,004× | 3,210× |
| Conferma dalla sottomissione P95 | ms | 13,879 | 14,735 | 13,690 | 13,844 | 13,819 | 4,156 | 1,056× | 0,940× | 0,983× | 0,888× | 1,000× | 3,339× |
| Conferma dalla sottomissione P99 | ms | 26,473 | 19,828 | 16,884 | 19,942 | 17,207 | 8,870 | 0,712× | 0,814× | 1,006× | 0,913× | 0,648× | 2,058× |
| Durata per operazione P50 | ms | 12,963 | 12,958 | 12,941 | 13,000 | 12,995 | 4,001 | 0,999× | 1,002× | 1,003× | 1,004× | 1,003× | 3,250× |
| Durata per operazione P95 | ms | 14,047 | 14,970 | 13,759 | 14,028 | 13,984 | 4,156 | 1,060× | 0,941× | 0,983× | 0,879× | 1,000× | 3,379× |
| Durata per operazione P99 | ms | 100,006 | 97,331 | 97,252 | 97,269 | 97,264 | 8,870 | 0,990× | 0,999× | 1,001× | 0,999× | 0,972× | 10,972× |
| Durata totale | ms | 858,715 | 892,929 | 855,305 | 925,383 | 888,312 | 267,487 | 1,015× | 0,994× | 1,052× | 1,011× | 1,030× | 3,450× |
| Operazioni durevoli | op/s | 74,53 | 71,67 | 74,83 | 69,16 | 72,05 | 239,26 | 0,985× | 1,006× | 0,950× | 0,989× | 0,971× | 0,290× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 64 | 64 | — | 1,000× | 1,000× | 1,000× | 1,000× | 1,000× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 1,000 | 1,000 | — | 1,000× | 1,000× | 1,000× | 1,000× | 1,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 0,001 | 5,373 | 0,794× | 1,092× | 0,955× | 0,773× | 0,656× | 0,000× |
| Estensione principale | MiB | 6,938 | 6,938 | 7,922 | 6,938 | 7,922 | 0,133 | 1,000× | 1,142× | 1,000× | 1,142× | 1,142× | 59,647× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 368,458 | 358,292 | 446,375 | 549,167 | 355,750 | 692,666 | 0,972× | 1,066× | 1,372× | 1,009× | 0,696× | 0,429× |
| Picco RSS | MiB | 9,906 | 9,984 | 10,000 | 9,953 | 9,969 | 7,031 | 1,008× | 0,998× | 0,998× | 0,998× | 1,003× | 1,413× |
| RSS alla fine del carico | MiB | 9,750 | 9,828 | 9,844 | 9,797 | 9,812 | 7,000 | 1,008× | 0,998× | 0,998× | 0,998× | 1,003× | 1,397× |
| Scritture attribuite | MiB | 9,250 | 9,250 | 8,250 | 9,250 | 8,250 | 1,012 | 1,000× | 0,892× | 1,000× | 0,892× | 0,892× | 8,154× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 138,922 | 141,342 | 137,512 | 142,501 | 139,460 | 14,879 | 1,017× | 0,973× | 1,008× | 0,989× | 1,004× | 9,373× |
| Energia attribuita | mJ | 92,266 | 92,377 | 93,227 | 92,895 | 93,015 | 3,382 | 0,991× | 1,034× | 1,007× | 1,010× | 1,010× | 28,132× |

#### 10.000 righe, 64 aggiornamenti, 2 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,188 | 0,201 | 0,230 | 0,170 | 0,156 | 0,063 | 1,002× | 0,989× | 0,733× | 0,687× | 0,712× | 2,178× |
| Preparazione P95 | ms | 0,343 | 0,340 | 0,338 | 0,306 | 0,311 | 4,523 | 0,972× | 0,995× | 0,839× | 0,936× | 0,950× | 0,068× |
| Preparazione P99 | ms | 81,715 | 81,846 | 82,218 | 81,124 | 82,183 | 8,722 | 0,997× | 0,991× | 0,991× | 1,000× | 1,001× | 9,479× |
| Conferma dal commit P50 | ms | 16,433 | 16,343 | 15,632 | 12,840 | 12,830 | 3,941 | 1,024× | 0,980× | 0,786× | 0,785× | 0,781× | 3,238× |
| Conferma dal commit P95 | ms | 26,697 | 26,721 | 27,747 | 14,675 | 14,643 | 5,112 | 1,034× | 0,968× | 0,549× | 0,510× | 0,534× | 3,003× |
| Conferma dal commit P99 | ms | 30,664 | 32,566 | 28,936 | 20,893 | 26,454 | 8,792 | 1,062× | 0,924× | 0,646× | 0,627× | 0,931× | 3,009× |
| Conferma dalla sottomissione P50 | ms | 16,433 | 16,344 | 15,632 | 12,840 | 12,830 | 4,934 | 1,024× | 0,980× | 0,786× | 0,785× | 0,781× | 2,609× |
| Conferma dalla sottomissione P95 | ms | 26,697 | 26,721 | 27,747 | 14,675 | 14,643 | 8,818 | 1,034× | 0,968× | 0,549× | 0,510× | 0,534× | 1,573× |
| Conferma dalla sottomissione P99 | ms | 30,664 | 32,566 | 28,936 | 20,893 | 26,454 | 13,081 | 1,062× | 0,924× | 0,646× | 0,627× | 0,931× | 2,058× |
| Durata per operazione P50 | ms | 17,066 | 16,986 | 19,507 | 12,984 | 12,996 | 4,934 | 1,067× | 0,987× | 0,764× | 0,765× | 0,762× | 2,635× |
| Durata per operazione P95 | ms | 27,920 | 28,984 | 28,993 | 15,008 | 14,994 | 8,818 | 1,035× | 0,970× | 0,555× | 0,479× | 0,535× | 1,597× |
| Durata per operazione P99 | ms | 110,398 | 112,342 | 110,269 | 98,314 | 99,156 | 13,081 | 1,018× | 0,998× | 0,898× | 0,889× | 0,889× | 7,828× |
| Durata totale | ms | 876,428 | 884,301 | 923,422 | 489,431 | 500,354 | 259,137 | 1,011× | 0,989× | 0,573× | 0,555× | 0,567× | 1,864× |
| Operazioni durevoli | op/s | 73,02 | 72,37 | 69,31 | 130,76 | 127,91 | 246,97 | 0,989× | 1,011× | 1,744× | 1,801× | 1,765× | 0,536× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 32 | 32 | — | 1,000× | 1,000× | 0,500× | 0,500× | 0,500× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 2,000 | 2,000 | — | 1,000× | 1,000× | 2,000× | 2,000× | 2,000× | — |
| Checkpoint finale | ms | 0,002 | 0,001 | 0,002 | 0,001 | 0,001 | 5,280 | 0,875× | 1,000× | 0,714× | 0,849× | 0,643× | 0,000× |
| Estensione principale | MiB | 7,438 | 7,438 | 7,922 | 4,438 | 4,922 | 0,133 | 1,000× | 1,065× | 0,597× | 0,662× | 0,662× | 37,059× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 427,334 | 399,833 | 457,292 | 369,542 | 395,333 | 831,959 | 1,063× | 1,156× | 0,805× | 0,840× | 0,981× | 0,419× |
| Picco RSS | MiB | 10,125 | 10,172 | 10,188 | 10,250 | 10,203 | 7,078 | 1,005× | 1,002× | 1,006× | 1,002× | 1,006× | 1,442× |
| RSS alla fine del carico | MiB | 9,812 | 9,859 | 9,875 | 10,000 | 9,953 | 7,016 | 1,005× | 1,002× | 1,013× | 1,008× | 1,013× | 1,419× |
| Scritture attribuite | MiB | 9,250 | 9,250 | 8,250 | 5,625 | 4,625 | 1,012 | 1,000× | 0,892× | 0,608× | 0,500× | 0,500× | 4,571× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 148,718 | 153,570 | 159,896 | 117,180 | 118,689 | 19,944 | 1,006× | 0,982× | 0,733× | 0,755× | 0,760× | 5,951× |
| Energia attribuita | mJ | 95,477 | 94,311 | 96,969 | 91,567 | 90,635 | 2,701 | 0,997× | 1,003× | 0,975× | 0,961× | 0,960× | 34,356× |

#### 10.000 righe, 64 aggiornamenti, 4 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,272 | 0,292 | 0,276 | 0,131 | 0,130 | 4,630 | 1,077× | 0,938× | 0,449× | 0,466× | 0,480× | 0,028× |
| Preparazione P95 | ms | 81,403 | 80,865 | 80,983 | 80,564 | 80,634 | 12,090 | 0,992× | 1,001× | 1,000× | 1,001× | 0,990× | 6,676× |
| Preparazione P99 | ms | 81,554 | 81,011 | 81,131 | 80,712 | 80,780 | 16,513 | 0,992× | 1,001× | 1,000× | 1,001× | 0,990× | 4,973× |
| Conferma dal commit P50 | ms | 25,688 | 29,001 | 29,171 | 12,825 | 12,826 | 3,928 | 1,102× | 0,985× | 0,442× | 0,442× | 0,499× | 3,265× |
| Conferma dal commit P95 | ms | 51,546 | 52,291 | 52,355 | 16,577 | 15,600 | 4,394 | 1,014× | 1,001× | 0,320× | 0,301× | 0,303× | 3,627× |
| Conferma dal commit P99 | ms | 55,513 | 57,518 | 56,024 | 16,582 | 15,607 | 8,333 | 1,053× | 0,999× | 0,288× | 0,270× | 0,284× | 1,913× |
| Conferma dalla sottomissione P50 | ms | 25,688 | 29,001 | 29,171 | 12,825 | 12,826 | 8,036 | 1,102× | 0,985× | 0,442× | 0,442× | 0,499× | 1,595× |
| Conferma dalla sottomissione P95 | ms | 51,546 | 52,292 | 52,355 | 16,577 | 15,600 | 16,014 | 1,014× | 1,001× | 0,320× | 0,301× | 0,303× | 0,972× |
| Conferma dalla sottomissione P99 | ms | 55,513 | 57,518 | 56,024 | 16,582 | 15,607 | 20,367 | 1,053× | 0,999× | 0,288× | 0,270× | 0,284× | 0,770× |
| Durata per operazione P50 | ms | 27,450 | 32,746 | 33,244 | 12,989 | 12,996 | 8,039 | 1,202× | 0,964× | 0,397× | 0,397× | 0,474× | 1,614× |
| Durata per operazione P95 | ms | 98,200 | 97,338 | 98,287 | 97,308 | 96,356 | 16,035 | 0,991× | 1,010× | 1,000× | 0,991× | 0,981× | 6,021× |
| Durata per operazione P99 | ms | 134,300 | 134,299 | 136,212 | 97,318 | 96,367 | 20,372 | 1,016× | 1,015× | 0,724× | 0,718× | 0,723× | 4,773× |
| Durata totale | ms | 848,302 | 869,813 | 872,542 | 292,413 | 284,894 | 239,710 | 1,025× | 0,998× | 0,331× | 0,326× | 0,336× | 1,188× |
| Operazioni durevoli | op/s | 75,44 | 73,58 | 73,35 | 218,87 | 224,64 | 266,99 | 0,976× | 1,002× | 3,023× | 3,064× | 2,978× | 0,841× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 16 | 16 | — | 1,000× | 1,000× | 0,250× | 0,250× | 0,250× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 4,000 | 4,000 | — | 1,000× | 1,000× | 4,000× | 4,000× | 4,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,002 | 0,000 | 0,001 | 5,074 | 0,799× | 1,200× | 0,473× | 0,600× | 0,464× | 0,000× |
| Estensione principale | MiB | 7,688 | 7,688 | 7,922 | 3,188 | 3,422 | 0,133 | 1,000× | 1,030× | 0,415× | 0,445× | 0,445× | 25,765× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 527,125 | 385,166 | 530,167 | 316,667 | 302,708 | 764,708 | 0,773× | 1,342× | 0,703× | 0,721× | 0,574× | 0,370× |
| Picco RSS | MiB | 10,453 | 10,547 | 10,516 | 10,609 | 10,641 | 7,328 | 1,009× | 1,000× | 1,007× | 1,009× | 1,019× | 1,451× |
| RSS alla fine del carico | MiB | 9,828 | 9,922 | 9,891 | 10,125 | 10,141 | 7,219 | 1,010× | 1,000× | 1,020× | 1,022× | 1,033× | 1,406× |
| Scritture attribuite | MiB | 9,250 | 9,250 | 8,250 | 3,812 | 2,812 | 1,012 | 1,000× | 0,892× | 0,412× | 0,304× | 0,304× | 2,780× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 150,675 | 152,381 | 154,469 | 96,576 | 96,389 | 18,097 | 1,028× | 1,015× | 0,628× | 0,633× | 0,641× | 5,335× |
| Energia attribuita | mJ | 94,309 | 95,157 | 95,352 | 93,677 | 93,623 | 2,971 | 1,009× | 1,002× | 0,989× | 0,983× | 0,993× | 31,588× |

#### 10.000 righe, 64 aggiornamenti, 8 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,476 | 0,464 | 0,440 | 0,194 | 0,192 | 15,779 | 1,008× | 0,860× | 0,417× | 0,413× | 0,416× | 0,013× |
| Preparazione P95 | ms | 81,182 | 81,699 | 81,108 | 81,145 | 81,156 | 27,985 | 0,999× | 0,998× | 0,993× | 0,995× | 0,999× | 2,900× |
| Preparazione P99 | ms | 81,300 | 81,822 | 81,231 | 81,273 | 81,289 | 31,710 | 0,999× | 0,998× | 0,993× | 0,995× | 0,999× | 2,561× |
| Conferma dal commit P50 | ms | 54,687 | 53,079 | 54,665 | 12,663 | 12,663 | 3,956 | 0,980× | 1,030× | 0,229× | 0,239× | 0,231× | 3,196× |
| Conferma dal commit P95 | ms | 104,051 | 103,106 | 103,320 | 16,686 | 17,859 | 4,622 | 0,963× | 1,011× | 0,161× | 0,174× | 0,172× | 3,749× |
| Conferma dal commit P99 | ms | 111,127 | 106,221 | 106,737 | 16,705 | 17,867 | 7,729 | 0,988× | 1,019× | 0,158× | 0,169× | 0,155× | 2,123× |
| Conferma dalla sottomissione P50 | ms | 54,687 | 53,079 | 54,665 | 12,663 | 12,663 | 19,755 | 0,980× | 1,030× | 0,229× | 0,239× | 0,231× | 0,641× |
| Conferma dalla sottomissione P95 | ms | 104,051 | 103,106 | 103,320 | 16,686 | 17,859 | 31,980 | 0,963× | 1,011× | 0,161× | 0,174× | 0,172× | 0,541× |
| Conferma dalla sottomissione P99 | ms | 111,127 | 106,221 | 106,738 | 16,705 | 17,867 | 35,714 | 0,988× | 1,019× | 0,158× | 0,169× | 0,155× | 0,460× |
| Durata per operazione P50 | ms | 64,967 | 64,945 | 64,036 | 12,951 | 12,958 | 19,780 | 0,984× | 0,986× | 0,200× | 0,199× | 0,199× | 0,655× |
| Durata per operazione P95 | ms | 148,172 | 148,101 | 149,254 | 98,054 | 99,240 | 32,002 | 1,006× | 1,001× | 0,665× | 0,666× | 0,656× | 3,045× |
| Durata per operazione P99 | ms | 185,209 | 184,187 | 188,246 | 98,079 | 99,246 | 35,744 | 0,994× | 1,002× | 0,531× | 0,528× | 0,528× | 2,793× |
| Durata totale | ms | 914,450 | 886,240 | 906,369 | 190,160 | 190,432 | 269,205 | 0,969× | 1,001× | 0,208× | 0,214× | 0,207× | 0,705× |
| Operazioni durevoli | op/s | 69,99 | 72,22 | 70,61 | 336,56 | 336,08 | 237,74 | 1,032× | 0,999× | 4,808× | 4,683× | 4,832× | 1,418× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 8 | 8 | — | 1,000× | 1,000× | 0,125× | 0,125× | 0,125× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 8,000 | 8,000 | — | 1,000× | 1,000× | 8,000× | 8,000× | 8,000× | — |
| Checkpoint finale | ms | 0,003 | 0,001 | 0,001 | 0,000 | 0,000 | 5,023 | 0,351× | 0,999× | 0,296× | 0,300× | 0,098× | 0,000× |
| Estensione principale | MiB | 7,812 | 7,812 | 7,922 | 2,516 | 2,625 | 0,133 | 1,000× | 1,014× | 0,322× | 0,336× | 0,336× | 19,765× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 454,792 | 378,417 | 482,208 | 182,875 | 162,125 | 629,458 | 0,832× | 1,267× | 0,366× | 0,505× | 0,450× | 0,304× |
| Picco RSS | MiB | 11,078 | 11,172 | 11,172 | 10,609 | 10,578 | 7,703 | 1,007× | 1,000× | 0,950× | 0,945× | 0,954× | 1,373× |
| RSS alla fine del carico | MiB | 9,828 | 9,922 | 9,922 | 9,781 | 9,734 | 7,547 | 1,008× | 1,000× | 0,984× | 0,983× | 0,992× | 1,290× |
| Scritture attribuite | MiB | 9,250 | 9,250 | 8,250 | 2,812 | 1,859 | 1,012 | 1,000× | 0,892× | 0,304× | 0,201× | 0,201× | 1,838× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 153,875 | 154,750 | 155,435 | 96,064 | 95,757 | 20,399 | 1,011× | 1,004× | 0,616× | 0,619× | 0,622× | 4,720× |
| Energia attribuita | mJ | 95,129 | 94,706 | 95,314 | 92,901 | 92,777 | 4,758 | 0,990× | 1,030× | 0,985× | 0,980× | 0,977× | 19,463× |

#### 100.000 righe, 64 aggiornamenti, 1 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,177 | 0,174 | 0,171 | 0,175 | 0,174 | 0,011 | 0,975× | 1,011× | 1,024× | 1,016× | 0,975× | 15,034× |
| Preparazione P95 | ms | 0,223 | 0,195 | 0,199 | 0,199 | 0,204 | 0,034 | 0,864× | 1,042× | 1,030× | 1,059× | 0,915× | 6,056× |
| Preparazione P99 | ms | 817,198 | 818,586 | 815,785 | 817,372 | 816,110 | 0,059 | 0,999× | 0,999× | 0,999× | 1,000× | 0,999× | 13.851,864× |
| Conferma dal commit P50 | ms | 10,947 | 10,926 | 11,109 | 10,999 | 11,826 | 3,942 | 0,990× | 0,998× | 1,015× | 1,074× | 1,066× | 3,005× |
| Conferma dal commit P95 | ms | 12,812 | 12,213 | 12,729 | 12,891 | 12,892 | 4,016 | 0,934× | 0,995× | 1,055× | 1,059× | 1,003× | 3,209× |
| Conferma dal commit P99 | ms | 17,919 | 16,012 | 16,646 | 17,879 | 17,954 | 7,915 | 0,987× | 1,054× | 1,069× | 1,166× | 0,966× | 2,151× |
| Conferma dalla sottomissione P50 | ms | 10,947 | 10,926 | 11,109 | 10,999 | 11,826 | 3,963 | 0,990× | 0,998× | 1,015× | 1,074× | 1,066× | 2,997× |
| Conferma dalla sottomissione P95 | ms | 12,812 | 12,214 | 12,729 | 12,891 | 12,892 | 4,032 | 0,934× | 0,995× | 1,055× | 1,059× | 1,003× | 3,200× |
| Conferma dalla sottomissione P99 | ms | 17,919 | 16,012 | 16,647 | 17,879 | 17,954 | 7,933 | 0,987× | 1,054× | 1,069× | 1,166× | 0,966× | 2,146× |
| Durata per operazione P50 | ms | 11,124 | 11,031 | 11,200 | 11,115 | 11,921 | 3,963 | 0,993× | 0,996× | 1,010× | 1,079× | 1,068× | 3,033× |
| Durata per operazione P95 | ms | 13,004 | 12,295 | 12,911 | 13,016 | 13,012 | 4,032 | 0,933× | 0,996× | 1,059× | 1,058× | 1,000× | 3,227× |
| Durata per operazione P99 | ms | 832,420 | 832,406 | 833,320 | 833,537 | 833,163 | 7,933 | 1,000× | 1,000× | 0,998× | 0,998× | 1,000× | 104,668× |
| Durata totale | ms | 1.561,545 | 1.543,371 | 1.560,727 | 1.569,409 | 1.581,452 | 250,165 | 0,988× | 0,999× | 1,027× | 1,026× | 1,019× | 6,361× |
| Operazioni durevoli | op/s | 40,99 | 41,47 | 41,01 | 40,78 | 40,47 | 255,83 | 1,012× | 1,001× | 0,974× | 0,974× | 0,981× | 0,157× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 64 | 64 | — | 1,000× | 1,000× | 1,000× | 1,000× | 1,000× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 1,000 | 1,000 | — | 1,000× | 1,000× | 1,000× | 1,000× | 1,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 0,001 | 5,273 | 0,954× | 0,904× | 1,000× | 1,048× | 1,000× | 0,000× |
| Estensione principale | MiB | 13,750 | 13,750 | 14,734 | 13,750 | 14,734 | 1,477 | 1,000× | 1,072× | 1,000× | 1,072× | 1,072× | 9,979× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 264,292 | 260,250 | 263,750 | 277,125 | 259,417 | 547,542 | 0,989× | 1,013× | 1,065× | 0,999× | 0,982× | 0,467× |
| Picco RSS | MiB | 14,000 | 13,984 | 14,016 | 14,031 | 14,016 | 8,828 | 0,999× | 1,000× | 1,002× | 1,002× | 1,001× | 1,588× |
| RSS alla fine del carico | MiB | 13,844 | 13,828 | 13,859 | 13,875 | 13,859 | 8,797 | 0,999× | 1,000× | 1,002× | 1,002× | 1,001× | 1,575× |
| Scritture attribuite | MiB | 9,500 | 9,500 | 8,250 | 9,500 | 8,250 | 1,816 | 1,000× | 0,868× | 1,000× | 0,868× | 0,868× | 4,542× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 878,139 | 872,820 | 872,647 | 872,856 | 873,574 | 10,444 | 0,994× | 1,000× | 1,005× | 1,004× | 0,994× | 84,703× |
| Energia attribuita | mJ | 830,025 | 832,537 | 830,593 | 832,766 | 827,864 | 4,525 | 1,003× | 0,996× | 1,004× | 0,996× | 0,997× | 182,843× |

#### 100.000 righe, 64 aggiornamenti, 2 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,194 | 0,190 | 0,191 | 0,130 | 0,129 | 0,055 | 0,989× | 1,004× | 0,685× | 0,676× | 0,646× | 2,400× |
| Preparazione P95 | ms | 0,304 | 0,296 | 0,320 | 0,280 | 0,282 | 4,050 | 0,941× | 1,135× | 0,956× | 0,985× | 0,927× | 0,070× |
| Preparazione P99 | ms | 817,401 | 817,333 | 816,798 | 819,470 | 817,965 | 8,721 | 0,997× | 1,000× | 1,002× | 1,003× | 1,001× | 94,048× |
| Conferma dal commit P50 | ms | 15,744 | 15,851 | 14,790 | 11,733 | 11,820 | 3,964 | 0,950× | 0,893× | 0,733× | 0,745× | 0,747× | 2,989× |
| Conferma dal commit P95 | ms | 24,547 | 23,740 | 24,659 | 16,172 | 12,916 | 4,016 | 0,963× | 1,013× | 0,667× | 0,546× | 0,524× | 3,221× |
| Conferma dal commit P99 | ms | 26,665 | 26,845 | 26,619 | 17,729 | 16,138 | 8,663 | 0,960× | 0,996× | 0,692× | 0,635× | 0,615× | 1,859× |
| Conferma dalla sottomissione P50 | ms | 15,744 | 15,851 | 14,790 | 11,733 | 11,820 | 6,960 | 0,950× | 0,893× | 0,733× | 0,745× | 0,747× | 1,699× |
| Conferma dalla sottomissione P95 | ms | 24,547 | 23,741 | 24,659 | 16,172 | 12,916 | 8,014 | 0,963× | 1,013× | 0,667× | 0,546× | 0,524× | 1,612× |
| Conferma dalla sottomissione P99 | ms | 26,665 | 26,845 | 26,620 | 17,729 | 16,138 | 12,686 | 0,960× | 0,996× | 0,692× | 0,635× | 0,615× | 1,271× |
| Durata per operazione P50 | ms | 20,088 | 20,070 | 21,026 | 11,987 | 11,995 | 6,978 | 0,996× | 1,039× | 0,598× | 0,597× | 0,596× | 1,719× |
| Durata per operazione P95 | ms | 24,930 | 24,036 | 24,976 | 17,827 | 13,015 | 8,014 | 0,962× | 1,044× | 0,724× | 0,544× | 0,522× | 1,624× |
| Durata per operazione P99 | ms | 845,117 | 842,148 | 841,812 | 835,075 | 834,324 | 12,694 | 0,995× | 1,001× | 0,993× | 0,993× | 0,988× | 65,870× |
| Durata totale | ms | 1.555,140 | 1.552,246 | 1.565,877 | 1.210,154 | 1.207,321 | 259,128 | 0,989× | 1,003× | 0,785× | 0,781× | 0,772× | 4,684× |
| Operazioni durevoli | op/s | 41,15 | 41,23 | 40,87 | 52,89 | 53,01 | 246,98 | 1,011× | 0,997× | 1,274× | 1,280× | 1,296× | 0,213× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 32 | 32 | — | 1,000× | 1,000× | 0,500× | 0,500× | 0,500× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 2,000 | 2,000 | — | 1,000× | 1,000× | 2,000× | 2,000× | 2,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 0,001 | 5,223 | 0,826× | 1,042× | 0,952× | 0,825× | 0,827× | 0,000× |
| Estensione principale | MiB | 14,250 | 14,250 | 14,734 | 11,250 | 11,734 | 1,477 | 1,000× | 1,034× | 0,789× | 0,823× | 0,823× | 7,947× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 259,417 | 255,666 | 242,459 | 257,000 | 256,583 | 524,250 | 0,987× | 0,946× | 1,005× | 1,053× | 0,987× | 0,476× |
| Picco RSS | MiB | 14,109 | 14,234 | 14,203 | 14,281 | 14,297 | 8,844 | 1,008× | 0,998× | 1,003× | 1,002× | 1,012× | 1,615× |
| RSS alla fine del carico | MiB | 13,797 | 13,922 | 13,891 | 14,031 | 14,047 | 8,781 | 1,008× | 0,998× | 1,008× | 1,007× | 1,017× | 1,598× |
| Scritture attribuite | MiB | 9,500 | 9,500 | 8,250 | 5,750 | 4,625 | 1,816 | 1,000× | 0,868× | 0,605× | 0,487× | 0,487× | 2,546× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 883,508 | 879,587 | 880,001 | 850,304 | 848,753 | 14,072 | 0,996× | 1,001× | 0,967× | 0,967× | 0,961× | 60,029× |
| Energia attribuita | mJ | 832,278 | 830,465 | 830,926 | 831,190 | 829,451 | 4,862 | 0,998× | 1,000× | 1,001× | 0,998× | 0,997× | 170,331× |

#### 100.000 righe, 64 aggiornamenti, 4 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,292 | 0,286 | 0,174 | 0,135 | 0,133 | 7,038 | 1,005× | 0,597× | 0,473× | 0,475× | 0,476× | 0,019× |
| Preparazione P95 | ms | 817,340 | 815,331 | 816,809 | 816,256 | 815,908 | 11,047 | 0,998× | 1,002× | 1,003× | 1,001× | 0,998× | 73,859× |
| Preparazione P99 | ms | 817,500 | 815,488 | 816,979 | 816,443 | 816,087 | 15,293 | 0,998× | 1,002× | 1,003× | 1,001× | 0,998× | 53,449× |
| Conferma dal commit P50 | ms | 26,912 | 28,778 | 26,744 | 11,875 | 11,844 | 3,921 | 1,089× | 0,958× | 0,411× | 0,411× | 0,439× | 3,022× |
| Conferma dal commit P95 | ms | 48,516 | 48,770 | 47,619 | 16,217 | 16,212 | 4,013 | 1,004× | 0,985× | 0,326× | 0,326× | 0,327× | 4,029× |
| Conferma dal commit P99 | ms | 50,763 | 52,767 | 52,817 | 16,223 | 16,220 | 8,198 | 1,054× | 1,001× | 0,308× | 0,302× | 0,320× | 1,941× |
| Conferma dalla sottomissione P50 | ms | 26,912 | 28,778 | 26,744 | 11,875 | 11,844 | 10,929 | 1,089× | 0,958× | 0,411× | 0,411× | 0,439× | 1,087× |
| Conferma dalla sottomissione P95 | ms | 48,516 | 48,770 | 47,619 | 16,217 | 16,212 | 15,007 | 1,004× | 0,985× | 0,326× | 0,326× | 0,327× | 1,081× |
| Conferma dalla sottomissione P99 | ms | 50,763 | 52,767 | 52,817 | 16,223 | 16,220 | 19,248 | 1,054× | 1,001× | 0,308× | 0,302× | 0,320× | 0,838× |
| Durata per operazione P50 | ms | 33,130 | 34,045 | 32,982 | 12,046 | 12,015 | 10,933 | 0,999× | 0,944× | 0,353× | 0,353× | 0,363× | 1,102× |
| Durata per operazione P95 | ms | 833,064 | 832,130 | 834,094 | 832,744 | 832,026 | 15,015 | 0,999× | 1,002× | 1,002× | 1,001× | 1,000× | 55,412× |
| Durata per operazione P99 | ms | 867,736 | 868,133 | 866,998 | 832,754 | 832,033 | 19,250 | 0,999× | 1,001× | 0,960× | 0,960× | 0,961× | 43,315× |
| Durata totale | ms | 1.588,240 | 1.588,247 | 1.576,328 | 1.019,922 | 1.017,148 | 250,688 | 0,999× | 0,996× | 0,639× | 0,640× | 0,641× | 4,053× |
| Operazioni durevoli | op/s | 40,30 | 40,30 | 40,60 | 62,75 | 62,92 | 255,30 | 1,001× | 1,004× | 1,566× | 1,563× | 1,560× | 0,247× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 16 | 16 | — | 1,000× | 1,000× | 0,250× | 0,250× | 0,250× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 4,000 | 4,000 | — | 1,000× | 1,000× | 4,000× | 4,000× | 4,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 0,001 | 5,923 | 0,654× | 1,211× | 0,790× | 0,843× | 0,552× | 0,000× |
| Estensione principale | MiB | 14,500 | 14,500 | 14,734 | 10,000 | 10,234 | 1,477 | 1,000× | 1,016× | 0,690× | 0,706× | 0,706× | 6,931× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 245,375 | 253,083 | 247,334 | 243,125 | 237,416 | 566,416 | 1,031× | 0,963× | 0,982× | 0,967× | 0,945× | 0,404× |
| Picco RSS | MiB | 14,484 | 14,562 | 14,547 | 14,359 | 14,359 | 9,078 | 1,003× | 0,999× | 0,986× | 0,985× | 0,990× | 1,576× |
| RSS alla fine del carico | MiB | 13,859 | 13,938 | 13,922 | 13,859 | 13,859 | 9,000 | 1,003× | 0,999× | 0,994× | 0,993× | 0,999× | 1,540× |
| Scritture attribuite | MiB | 9,500 | 9,500 | 8,250 | 3,875 | 2,812 | 1,816 | 1,000× | 0,868× | 0,408× | 0,296× | 0,296× | 1,548× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 886,470 | 885,567 | 873,248 | 832,250 | 831,909 | 12,408 | 0,998× | 0,975× | 0,941× | 0,951× | 0,938× | 67,046× |
| Energia attribuita | mJ | 830,587 | 831,639 | 842,155 | 829,582 | 828,338 | 6,028 | 0,998× | 1,014× | 0,998× | 1,000× | 0,998× | 137,393× |

#### 100.000 righe, 64 aggiornamenti, 8 partecipanti

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Group commit | Group + COW | Riferimento | Ordinario/prima | COW/ordinario | Group/ordinario | Group+COW/ordinario | Group+COW/prima | Group+COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Preparazione P50 | ms | 0,442 | 0,475 | 0,472 | 0,201 | 0,198 | 14,003 | 0,984× | 1,054× | 0,454× | 0,418× | 0,462× | 0,014× |
| Preparazione P95 | ms | 818,303 | 817,091 | 818,299 | 818,054 | 818,968 | 27,909 | 0,999× | 0,999× | 1,001× | 0,997× | 1,001× | 29,334× |
| Preparazione P99 | ms | 818,459 | 817,225 | 818,443 | 818,197 | 819,112 | 30,850 | 0,999× | 0,999× | 1,001× | 0,997× | 1,001× | 26,551× |
| Conferma dal commit P50 | ms | 56,056 | 50,013 | 51,086 | 11,635 | 11,749 | 3,961 | 0,910× | 1,018× | 0,221× | 0,235× | 0,214× | 3,146× |
| Conferma dal commit P95 | ms | 97,466 | 97,583 | 100,066 | 16,438 | 16,625 | 4,008 | 0,979× | 1,032× | 0,168× | 0,170× | 0,171× | 4,148× |
| Conferma dal commit P99 | ms | 106,071 | 100,027 | 102,124 | 16,469 | 16,634 | 7,690 | 0,944× | 1,011× | 0,165× | 0,166× | 0,157× | 2,246× |
| Conferma dalla sottomissione P50 | ms | 56,057 | 50,013 | 51,086 | 11,635 | 11,749 | 17,881 | 0,910× | 1,018× | 0,221× | 0,235× | 0,214× | 0,659× |
| Conferma dalla sottomissione P95 | ms | 97,466 | 97,583 | 100,066 | 16,438 | 16,626 | 31,878 | 0,979× | 1,032× | 0,168× | 0,170× | 0,171× | 0,520× |
| Conferma dalla sottomissione P99 | ms | 106,071 | 100,027 | 102,124 | 16,469 | 16,634 | 34,835 | 0,944× | 1,011× | 0,165× | 0,166× | 0,157× | 0,466× |
| Durata per operazione P50 | ms | 60,942 | 60,949 | 62,964 | 11,949 | 12,046 | 17,941 | 0,968× | 1,031× | 0,196× | 0,203× | 0,197× | 0,676× |
| Durata per operazione P95 | ms | 878,853 | 881,720 | 880,957 | 834,549 | 834,439 | 31,901 | 1,003× | 0,999× | 0,949× | 0,943× | 0,948× | 26,184× |
| Durata per operazione P99 | ms | 912,815 | 917,780 | 915,989 | 834,572 | 834,460 | 34,856 | 1,005× | 0,999× | 0,914× | 0,909× | 0,914× | 23,940× |
| Durata totale | ms | 1.596,599 | 1.603,012 | 1.616,221 | 917,541 | 920,879 | 260,381 | 0,991× | 1,012× | 0,579× | 0,574× | 0,577× | 3,524× |
| Operazioni durevoli | op/s | 40,09 | 39,92 | 39,60 | 69,75 | 69,50 | 245,79 | 1,009× | 0,988× | 1,728× | 1,742× | 1,734× | 0,284× |
| Conflitti e ripetizioni | unità | 0 | 0 | 0 | 0 | 0 | 0 | — | — | — | — | — | — |
| Generazioni fisiche | unità | 64 | 64 | 64 | 8 | 8 | — | 1,000× | 1,000× | 0,125× | 0,125× | 0,125× | — |
| Modifiche logiche per generazione | op/generazione | 1,000 | 1,000 | 1,000 | 8,000 | 8,000 | — | 1,000× | 1,000× | 8,000× | 8,000× | 8,000× | — |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,000 | 0,000 | 5,730 | 0,761× | 1,106× | 0,316× | 0,250× | 0,174× | 0,000× |
| Estensione principale | MiB | 14,625 | 14,625 | 14,734 | 9,375 | 9,484 | 1,477 | 1,000× | 1,007× | 0,641× | 0,649× | 0,649× | 6,423× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 0 | 263.712 | — | — | — | — | — | 0,000× |
| Riapertura | µs | 247,166 | 254,625 | 264,583 | 248,000 | 240,083 | 540,291 | 1,073× | 1,021× | 1,024× | 0,929× | 0,997× | 0,418× |
| Picco RSS | MiB | 15,125 | 15,203 | 15,203 | 14,625 | 14,656 | 9,453 | 1,004× | 0,999× | 0,963× | 0,965× | 0,969× | 1,543× |
| RSS alla fine del carico | MiB | 13,875 | 13,953 | 13,953 | 13,828 | 13,828 | 9,312 | 1,005× | 0,999× | 0,992× | 0,991× | 0,998× | 1,483× |
| Scritture attribuite | MiB | 9,500 | 9,500 | 8,250 | 2,938 | 1,906 | 1,816 | 1,000× | 0,868× | 0,309× | 0,201× | 0,201× | 1,049× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — | — |
| CPU attribuita | ms | 889,247 | 888,191 | 889,029 | 833,280 | 834,057 | 17,415 | 0,999× | 1,001× | 0,941× | 0,935× | 0,940× | 48,004× |
| Energia attribuita | mJ | 833,443 | 830,712 | 831,043 | 831,392 | 830,309 | 6,455 | 0,997× | 0,999× | 1,000× | 0,997× | 0,996× | 128,125× |

### Caricamento durevole con protocollo COW

Stesso input SQL, stessa cardinalità e stessi valori della campagna precedente. L'intervallo commit e checkpoint comprende la pubblicazione, la verifica della dimensione WAL intermedia e il checkpoint esplicito. La verifica dopo la riapertura controlla ogni cella con il cursore nativo e con finestre SQL ordinate del riferimento. La telemetria di I/O esprime i byte attribuiti dal sistema operativo al processo; il testimone separato delle richieste software documenta il layout e l'ordine delle sincronizzazioni.

[CSV verificato](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/cow-bulk-summary.csv) · [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/cow-bulk-raw.jsonl)

#### 128 righe × 3 colonne

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Intento sigillato | Riferimento | Ordinario/prima | COW/ordinario | COW/prima | COW/intento | COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 0,243 | 0,255 | 0,234 | 0,226 | 0,105 | 1,023× | 0,900× | 0,920× | 1,005× | 2,130× |
| Commit | ms | 15,547 | 15,617 | 16,513 | 15,551 | 7,917 | 1,004× | 1,007× | 1,069× | 1,066× | 2,086× |
| Commit e checkpoint | ms | 15,552 | 15,621 | 16,517 | 15,556 | 11,993 | 1,004× | 1,007× | 1,069× | 1,066× | 1,377× |
| Durata totale | ms | 15,799 | 15,843 | 16,764 | 15,801 | 12,105 | 1,002× | 1,007× | 1,066× | 1,065× | 1,385× |
| Righe durevoli | righe/s | 8.101,56 | 8.079,24 | 7.635,58 | 8.100,52 | 10.574,03 | 0,998× | 0,993× | 0,938× | 0,939× | 0,722× |
| Checkpoint finale | ms | 0,000 | 0,000 | 0,000 | 0,000 | 4,053 | 0,798× | 1,332× | 0,856× | 1,000× | 0,000× |
| Estensione principale | MiB | 0,219 | 0,219 | 0,219 | 0,219 | 0,008 | 1,000× | 1,000× | 1,000× | 1,000× | 28,000× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 4.152 | — | — | — | — | 0,000× |
| Riapertura | µs | 211,500 | 227,958 | 212,167 | 234,125 | 464,375 | 1,065× | 1,009× | 0,977× | 0,926× | 0,432× |
| Picco RSS | MiB | 7,359 | 7,328 | 7,359 | 7,344 | 6,656 | 0,996× | 1,002× | 1,002× | 1,002× | 1,106× |
| RSS alla fine del carico | MiB | 7,359 | 7,328 | 7,359 | 7,344 | 6,656 | 0,996× | 1,002× | 1,002× | 1,002× | 1,106× |
| Scritture attribuite durante il commit | MiB | 0,137 | 0,137 | 0,129 | 0,137 | 0,020 | 1,000× | 0,943× | 0,943× | 0,943× | 6,600× |
| Letture attribuite durante il commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita durante il commit | ms | 1,004 | 1,013 | 0,910 | 1,035 | 0,298 | 0,973× | 0,947× | 0,920× | 0,972× | 3,244× |
| Scritture attribuite | MiB | 0,137 | 0,137 | 0,129 | 0,137 | 0,020 | 1,000× | 0,943× | 0,943× | 0,943× | 6,600× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita | ms | 1,258 | 1,277 | 1,151 | 1,276 | 0,413 | 0,964× | 0,952× | 0,919× | 0,981× | 2,842× |
| Energia attribuita | mJ | 1,335 | 1,189 | 1,251 | 1,316 | 0,840 | 0,985× | 0,975× | 0,934× | 0,967× | 1,470× |

#### 100.000 righe × 30 colonne

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Intento sigillato | Riferimento | Ordinario/prima | COW/ordinario | COW/prima | COW/intento | COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 291,184 | 289,486 | 290,137 | 290,148 | 333,501 | 0,994× | 1,001× | 0,996× | 0,999× | 0,870× |
| Commit | ms | 86,404 | 84,568 | 76,647 | 85,617 | 8,367 | 0,990× | 0,906× | 0,891× | 0,899× | 9,205× |
| Commit e checkpoint | ms | 86,433 | 84,603 | 76,671 | 85,644 | 35,170 | 0,990× | 0,906× | 0,891× | 0,899× | 2,173× |
| Durata totale | ms | 376,684 | 374,104 | 366,824 | 373,179 | 368,346 | 0,984× | 0,981× | 0,967× | 0,975× | 0,997× |
| Righe durevoli | righe/s | 265.474,54 | 267.305,26 | 272.610,42 | 267.967,98 | 271.483,75 | 1,016× | 1,020× | 1,034× | 1,025× | 1,003× |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 27,063 | 1,600× | 0,738× | 0,850× | 1,542× | 0,000× |
| Estensione principale | MiB | 16,344 | 16,344 | 16,344 | 16,344 | 11,227 | 1,000× | 1,000× | 1,000× | 1,000× | 1,456× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 11.840.912 | — | — | — | — | 0,000× |
| Riapertura | µs | 284,083 | 295,958 | 278,667 | 280,583 | 550,833 | 1,084× | 0,940× | 0,997× | 0,979× | 0,505× |
| Picco RSS | MiB | 13,828 | 13,844 | 13,797 | 13,797 | 9,375 | 0,999× | 0,994× | 0,998× | 0,997× | 1,469× |
| RSS alla fine del carico | MiB | 13,828 | 13,844 | 13,797 | 13,797 | 9,375 | 0,999× | 0,994× | 0,998× | 0,997× | 1,469× |
| Scritture attribuite durante il commit | MiB | 52,902 | 52,902 | 36,645 | 52,902 | 14,520 | 1,000× | 0,693× | 0,693× | 0,693× | 2,524× |
| Letture attribuite durante il commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita durante il commit | ms | 63,124 | 62,815 | 56,935 | 63,001 | 26,027 | 0,999× | 0,898× | 0,897× | 0,904× | 2,184× |
| Scritture attribuite | MiB | 76,965 | 76,965 | 60,707 | 76,965 | 22,523 | 1,000× | 0,789× | 0,789× | 0,789× | 2,695× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita | ms | 353,157 | 351,508 | 345,635 | 349,670 | 352,947 | 0,994× | 0,984× | 0,979× | 0,982× | 0,977× |
| Energia attribuita | mJ | 478,869 | 481,340 | 475,614 | 480,167 | 459,979 | 1,004× | 0,987× | 0,990× | 0,988× | 1,034× |

#### 1.000.000 righe × 30 colonne

| Indicatore | Unità | V3 prima | V3 ordinario | COW | Intento sigillato | Riferimento | Ordinario/prima | COW/ordinario | COW/prima | COW/intento | COW/riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Caricamento | ms | 2.821,295 | 2.871,181 | 2.853,427 | 2.840,160 | 3.321,243 | 1,019× | 0,994× | 1,013× | 0,998× | 0,863× |
| Commit | ms | 684,130 | 656,119 | 577,322 | 576,695 | 9,599 | 0,957× | 0,879× | 0,852× | 1,001× | 59,551× |
| Commit e checkpoint | ms | 684,163 | 656,149 | 577,346 | 576,714 | 152,791 | 0,957× | 0,878× | 0,852× | 1,001× | 3,816× |
| Durata totale | ms | 3.500,238 | 3.527,354 | 3.428,849 | 3.424,056 | 3.463,267 | 1,010× | 0,971× | 0,979× | 0,996× | 0,992× |
| Righe durevoli | righe/s | 285.694,83 | 283.498,62 | 291.643,02 | 292.051,33 | 288.744,68 | 0,990× | 1,030× | 1,022× | 1,004× | 1,008× |
| Checkpoint finale | ms | 0,001 | 0,001 | 0,001 | 0,001 | 143,049 | 0,947× | 0,781× | 0,742× | 1,190× | 0,000× |
| Estensione principale | MiB | 178,406 | 178,406 | 178,406 | 178,406 | 121,367 | 1,000× | 1,000× | 1,000× | 1,000× | 1,470× |
| WAL prima del checkpoint | B | 0 | 0 | 0 | 0 | 128.008.432 | — | — | — | — | 0,000× |
| Riapertura | µs | 315,292 | 311,042 | 321,667 | 307,875 | 663,792 | 1,001× | 1,018× | 0,965× | 1,012× | 0,498× |
| Picco RSS | MiB | 13,891 | 13,906 | 13,922 | 13,891 | 9,719 | 0,999× | 1,000× | 1,000× | 1,003× | 1,436× |
| RSS alla fine del carico | MiB | 13,891 | 13,906 | 13,922 | 13,891 | 9,719 | 0,999× | 1,000× | 1,000× | 1,003× | 1,436× |
| Scritture attribuite durante il commit | MiB | 547,160 | 547,160 | 368,602 | 368,617 | 123,469 | 1,000× | 0,674× | 0,674× | 1,000× | 2,985× |
| Letture attribuite durante il commit | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita durante il commit | ms | 657,437 | 631,292 | 554,355 | 545,516 | 141,996 | 0,962× | 0,878× | 0,845× | 1,017× | 3,927× |
| Scritture attribuite | MiB | 819,223 | 819,223 | 640,664 | 640,680 | 243,473 | 1,000× | 0,782× | 0,782× | 1,000× | 2,631× |
| Letture attribuite | MiB | 0,000 | 0,000 | 0,000 | 0,000 | 0,000 | — | — | — | — | — |
| CPU attribuita | ms | 3.454,311 | 3.483,518 | 3.392,196 | 3.380,379 | 3.439,518 | 1,015× | 0,974× | 0,982× | 0,997× | 0,987× |
| Energia attribuita | mJ | 4.712,609 | 4.756,699 | 4.684,911 | 4.671,427 | 4.487,995 | 1,006× | 0,987× | 0,989× | 1,001× | 1,042× |


## Campagna specifica di consolidamento incrementale

60 osservazioni native indipendenti, 5 coppie per profilo, due revisioni GlifiStore Release arm64.

La misura parte da un segmento fisico BIGINT nonnullable di otto colonne, con chiave primaria e quattro partecipanti massimi per batch. Le transazioni puntuali modificano una riga per ciascuno di uno o quattro gruppi su prefisso pienamente consolidato. Segue un append sparso esplicito di 32 righe. Le dimensioni finali sono 10.000, 100.000 e 1.000.000 righe. Il probe verifica prima della misura i locatori fisici effettivi del predecessore, incluse tutte le righe overlay e il suffisso, e conserva esattamente il main e il WAL vuoto. Il contratto di UPDATE puntuale su segmenti del motore precedente ammette il prefisso completamente consolidato; un UPDATE dopo l'append può demuovere la rappresentazione fisica. L'append di 32 righe segue il limite ammesso delle mutazioni strutturali sparse.

Il confronto temporale copre l'intera seconda consolidazione pubblica, inclusa la pubblicazione durevole. La preparazione iniziale, la cattura del predecessore e gli oracoli sono fuori dall'intervallo. Tutte le celle vengono confrontate con la formula indipendente dopo riapertura. Il probe controlla inoltre l'identità delle righe, la versione logica, la radice della chiave primaria e le coordinate PageRef di ogni gruppo preesistente osservato. Nel candidato ogni gruppo pulito conserva i propri riferimenti e ogni versione di riga; i gruppi sporchi sono riscritti. Le due revisioni usano entrambe la modalità di consolidamento paginata esplicitamente abilitata e la durabilità ordinaria. Il nuovo percorso conserva la scansione di validazione dei gruppi raggiunti e limita la ricostruzione delle celle ai gruppi sporchi.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/incremental-raw.jsonl) · [CSV completo](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/incremental-summary.csv) · [Ambiente e identità](incremental-environment.json) · [Comandi](incremental-commands.jsonl)

### Sintesi per profilo

| Righe | Gruppi con UPDATE | Gruppi sporchi effettivi | Gruppi puliti riutilizzati | Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10.000 | 1 | 2 | 4/4 | 14,642 → 14,450 | 50 → 15 | 2,301 → 0,555 | 10,828 → 10,844 | 0,925× |
| 10.000 | 4 | 5 | 1/1 | 15,593 → 13,622 | 50 → 30 | 2,301 → 1,336 | 10,766 → 10,875 | 0,872× |
| 100.000 | 1 | 2 | 54/54 | 38,202 → 19,508 | 432 → 15 | 26,426 → 0,605 | 17,188 → 17,250 | 0,495× |
| 100.000 | 4 | 5 | 51/51 | 39,964 → 21,888 | 432 → 30 | 26,426 → 1,387 | 17,109 → 17,266 | 0,520× |
| 1.000.000 | 1 | 2 | 557/557 | 304,425 → 111,902 | 4.280 → 18 | 268,574 → 0,559 | 17,375 → 17,391 | 0,371× |
| 1.000.000 | 4 | 5 | 554/554 | 299,862 → 112,658 | 4.280 → 33 | 268,574 → 1,594 | 17,344 → 17,391 | 0,375× |

### Risultati completi

Le celle sono mediane per revisione. Il rapporto è la mediana dei rapporti candidato/precedente delle coppie indipendenti. Il trattino indica un denominatore nullo. L'RSS di picco include la preparazione già completata; l'incremento rispetto alla misura precedente descrive il nuovo massimo osservato, inclusi gli overhead di processo. I byte attribuiti dal sistema e l'estensione del main sono grandezze distinte. I dati non misurano scritture fisiche del dispositivo.

#### 10.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 14,642 | 14,450 | 0,925× |
| File principale prima | MiB | 2,031 | 2,031 | 1,000× |
| File principale dopo | MiB | 2,812 | 2,266 | 0,806× |
| Pagine aggiunte al file principale | pagine | 50 | 15 | 0,300× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 4 | 4 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 4 | — |
| Scritture attribuite dal sistema | MiB | 2,301 | 0,555 | 0,241× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 3,134 | 2,223 | 0,703× |
| RSS corrente dopo consolidamento | MiB | 10,828 | 10,844 | 1,001× |
| Picco RSS fino alla fine del consolidamento | MiB | 10,828 | 10,844 | 1,001× |
| Picco RSS prima del consolidamento | MiB | 10,688 | 10,703 | 1,001× |
| Incremento del picco RSS | MiB | 0,141 | 0,109 | 1,000× |

#### 10.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 15,593 | 13,622 | 0,872× |
| File principale prima | MiB | 2,078 | 2,078 | 1,000× |
| File principale dopo | MiB | 2,859 | 2,547 | 0,891× |
| Pagine aggiunte al file principale | pagine | 50 | 30 | 0,600× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 1 | 1 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 1 | — |
| Scritture attribuite dal sistema | MiB | 2,301 | 1,336 | 0,581× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 3,259 | 2,975 | 0,933× |
| RSS corrente dopo consolidamento | MiB | 10,766 | 10,875 | 1,006× |
| Picco RSS fino alla fine del consolidamento | MiB | 10,766 | 10,875 | 1,006× |
| Picco RSS prima del consolidamento | MiB | 10,641 | 10,781 | 1,013× |
| Incremento del picco RSS | MiB | 0,125 | 0,062 | 0,600× |

#### 100.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 38,202 | 19,508 | 0,495× |
| File principale prima | MiB | 16,188 | 16,188 | 1,000× |
| File principale dopo | MiB | 22,938 | 16,422 | 0,716× |
| Pagine aggiunte al file principale | pagine | 432 | 15 | 0,035× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 54 | 54 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 54 | — |
| Scritture attribuite dal sistema | MiB | 26,426 | 0,605 | 0,023× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 26,455 | 10,990 | 0,415× |
| RSS corrente dopo consolidamento | MiB | 17,188 | 17,250 | 1,004× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,188 | 17,250 | 1,004× |
| Picco RSS prima del consolidamento | MiB | 17,062 | 17,125 | 1,004× |
| Incremento del picco RSS | MiB | 0,125 | 0,125 | 1,143× |

#### 100.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 39,964 | 21,888 | 0,520× |
| File principale prima | MiB | 16,234 | 16,234 | 1,000× |
| File principale dopo | MiB | 22,984 | 16,703 | 0,727× |
| Pagine aggiunte al file principale | pagine | 432 | 30 | 0,069× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 51 | 51 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 51 | — |
| Scritture attribuite dal sistema | MiB | 26,426 | 1,387 | 0,052× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 26,501 | 11,734 | 0,443× |
| RSS corrente dopo consolidamento | MiB | 17,109 | 17,266 | 1,008× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,109 | 17,266 | 1,008× |
| Picco RSS prima del consolidamento | MiB | 17,016 | 17,156 | 1,008× |
| Incremento del picco RSS | MiB | 0,094 | 0,109 | 1,167× |

#### 1.000.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 304,425 | 111,902 | 0,371× |
| File principale prima | MiB | 161,922 | 161,922 | 1,000× |
| File principale dopo | MiB | 228,797 | 162,203 | 0,709× |
| Pagine aggiunte al file principale | pagine | 4.280 | 18 | 0,004× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 557 | 557 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 557 | — |
| Scritture attribuite dal sistema | MiB | 268,574 | 0,559 | 0,002× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 273,918 | 100,505 | 0,369× |
| RSS corrente dopo consolidamento | MiB | 17,375 | 17,391 | 1,000× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,375 | 17,391 | 1,000× |
| Picco RSS prima del consolidamento | MiB | 17,234 | 17,250 | 0,999× |
| Incremento del picco RSS | MiB | 0,125 | 0,141 | 1,125× |

#### 1.000.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 299,862 | 112,658 | 0,375× |
| File principale prima | MiB | 161,969 | 161,969 | 1,000× |
| File principale dopo | MiB | 228,844 | 162,484 | 0,710× |
| Pagine aggiunte al file principale | pagine | 4.280 | 33 | 0,008× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 554 | 554 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 554 | — |
| Scritture attribuite dal sistema | MiB | 268,574 | 1,594 | 0,006× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 267,708 | 100,371 | 0,384× |
| RSS corrente dopo consolidamento | MiB | 17,344 | 17,391 | 1,000× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,344 | 17,391 | 1,000× |
| Picco RSS prima del consolidamento | MiB | 17,188 | 17,250 | 1,000× |
| Incremento del picco RSS | MiB | 0,141 | 0,141 | 1,000× |

Il profilo resta delimitato alle identità dense, ai BIGINT nonnullable, alla geometria compatibile dei gruppi e all'owner verificato. Altri tipi SQL, identità frammentate, consolidamento incrementale a più segmenti e politiche adattive in background restano aperti.

## Campagna specifica JOIN su chiavi composte

Otto profili con cinque osservazioni indipendenti per ciascun braccio delta e consolidato, precedente e candidato, e per il motore SQL di riferimento. Ogni query misurata restituisce sei celle ordinate per ogni coppia corrispondente e soddisfa l'oracolo indipendente completo di coppie e valori. I descrittori nativi vengono verificati dopo la misura per accertare la rappresentazione fisica.

La prima query segue la riapertura del database durevole. La popolazione dei campioni caldi esclude la prima query. Ogni latenza misura la chiamata pubblica di query, inclusi binding, letture delle sorgenti, JOIN, ordinamento richiesto e materializzazione. Le misure di processo nel ciclo comprendono la verifica indipendente dopo ogni chiamata. Il picco RSS include la preparazione e la riapertura, con una misura separata del picco precedente al ciclo.

Il piccolo profilo USING raggiunge la soglia di ammissione inline. Il piccolo profilo ON usa il comparatore ordinario. I profili USING/NATURAL inline e paginati esercitano tuple di interi con segno ripetute e sorgenti promosse. Il profilo ON selettivo si avvicina al limite del lavoro logico delle coppie nell'algoritmo ordinario. Il profilo ON skew presenta tuple destre ripetute. Le verifiche native di fallimento SQL avvengono fuori dagli intervalli misurati e comprendono errori di proiezione e precedenza del limite di lavoro ON. Il motore di riferimento adotta il proprio contratto per il limite di lavoro e la divisione.

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/compound-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/compound-raw.jsonl) · [Ambiente](compound-environment.json) · [Comandi](compound-commands.jsonl)

### Mediana delle query calde

| Profilo | Sinistra × destra | Coppie | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Speedup delta | Speedup consolidato |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| using-small | 16 × 8 | 15 | 17,42 µs | 14,75 µs | 14,67 µs | 16,58 µs | 24,46 µs | 1,039× | 1,035× |
| using-inline | 4.096 × 64 | 7.710 | 2,807 ms | 2,796 ms | 2,897 ms | 2,897 ms | 3,172 ms | 1,005× | 0,993× |
| natural-inline | 4.096 × 64 | 7.710 | 2,777 ms | 2,772 ms | 2,907 ms | 2,886 ms | 3,178 ms | 0,994× | 1,005× |
| using-paged | 20.000 × 20.000 | 37.646 | 337,455 ms | 29,400 ms | 337,702 ms | 30,542 ms | 28,334 ms | 11,459× | 11,067× |
| natural-paged | 20.000 × 20.000 | 18.823 | 95,581 ms | 16,937 ms | 96,458 ms | 18,132 ms | 20,886 ms | 5,628× | 5,301× |
| on-small | 16 × 8 | 15 | 59,46 µs | 55,71 µs | 50,67 µs | 50,83 µs | 24,54 µs | 0,971× | 0,997× |
| on-selective | 1.024 × 1.024 | 963 | 732,62 µs | 730,50 µs | 816,88 µs | 829,29 µs | 955,12 µs | 1,006× | 0,992× |
| on-skew | 512 × 256 | 15.392 | 3,192 ms | 3,195 ms | 3,235 ms | 3,275 ms | 5,217 ms | 1,004× | 0,988× |

Lo speedup è l'inverso della mediana dei cinque rapporti appaiati candidato/precedente delle mediane calde. Valori superiori a uno indicano una riduzione della latenza.

### Picco della memoria residente fino alla fine delle query

| Profilo | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: |
| using-small | 8,062 MiB | 8,172 MiB | 8,578 MiB | 8,641 MiB | 6,812 MiB |
| using-inline | 10,656 MiB | 10,875 MiB | 10,969 MiB | 11,297 MiB | 9,141 MiB |
| natural-inline | 10,578 MiB | 10,844 MiB | 10,984 MiB | 11,281 MiB | 9,141 MiB |
| using-paged | 24,141 MiB | 23,375 MiB | 28,109 MiB | 27,266 MiB | 21,094 MiB |
| natural-paged | 20,328 MiB | 18,516 MiB | 24,375 MiB | 22,797 MiB | 13,766 MiB |
| on-small | 8,047 MiB | 8,000 MiB | 8,578 MiB | 8,578 MiB | 6,828 MiB |
| on-selective | 8,938 MiB | 8,953 MiB | 9,688 MiB | 9,969 MiB | 7,344 MiB |
| on-skew | 11,922 MiB | 12,000 MiB | 12,156 MiB | 12,359 MiB | 11,094 MiB |

### Risultati completi per profilo

Il rapporto candidato/precedente è la mediana dei rapporti delle singole osservazioni appaiate. Un trattino indica un rapporto indisponibile per un denominatore nullo. Il throughput usa la somma degli intervalli delle chiamate pubbliche di query. Un rapporto superiore a uno indica un aumento del throughput.

#### using-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 249,71 µs | 271,42 µs | 362,04 µs | 393,29 µs | 78,58 µs | 1,037× | 1,022× |
| Query calda P50 | 17,42 µs | 14,75 µs | 14,67 µs | 16,58 µs | 24,46 µs | 0,963× | 0,966× |
| Query calda P95 | 27,21 µs | 30,75 µs | 28,67 µs | 31,25 µs | 35,75 µs | 1,130× | 1,090× |
| Somma delle durate delle query | 870,42 µs | 820,33 µs | 943,67 µs | 1,007 ms | 906,16 µs | 0,992× | 0,962× |
| Righe restituite/s | 551.458 | 585.128 | 508.653 | 476.683 | 529.705 | 1,008× | 1,039× |
| Preparazione durevole e chiusura | 44,872 ms | 45,351 ms | 57,402 ms | 57,888 ms | 20,103 ms | 1,006× | 1,011× |
| Riapertura | 282,75 µs | 401,79 µs | 285,00 µs | 311,96 µs | 480,38 µs | 1,390× | 0,978× |
| Ciclo di query compreso oracolo | 912,33 µs | 848,54 µs | 971,67 µs | 1,038 ms | 943,83 µs | 0,993× | 0,970× |
| CPU del processo nel ciclo di query | 923,00 µs | 877,00 µs | 999,00 µs | 1,066 ms | 955,00 µs | 0,995× | 0,967× |
| Picco RSS prima delle query | 7,203 MiB | 7,250 MiB | 7,594 MiB | 7,641 MiB | 6,594 MiB | 1,009× | 1,006× |
| Picco RSS fino alla fine delle query | 8,062 MiB | 8,172 MiB | 8,578 MiB | 8,641 MiB | 6,812 MiB | 1,010× | 1,011× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

#### using-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,280 ms | 3,263 ms | 3,388 ms | 3,458 ms | 3,581 ms | 1,001× | 1,016× |
| Query calda P50 | 2,807 ms | 2,796 ms | 2,897 ms | 2,897 ms | 3,172 ms | 0,995× | 1,007× |
| Query calda P95 | 2,864 ms | 2,840 ms | 2,954 ms | 2,981 ms | 3,219 ms | 0,994× | 0,998× |
| Somma delle durate delle query | 20,155 ms | 20,073 ms | 20,877 ms | 20,943 ms | 22,682 ms | 0,997× | 1,001× |
| Righe restituite/s | 2.677.803 | 2.688.670 | 2.585.162 | 2.577.020 | 2.379.416 | 1,003× | 0,999× |
| Preparazione durevole e chiusura | 46,139 ms | 46,976 ms | 60,113 ms | 59,439 ms | 23,820 ms | 1,015× | 0,989× |
| Riapertura | 214,29 µs | 210,83 µs | 216,83 µs | 211,88 µs | 459,38 µs | 0,998× | 1,001× |
| Ciclo di query compreso oracolo | 22,548 ms | 22,496 ms | 23,255 ms | 23,357 ms | 25,079 ms | 0,997× | 1,001× |
| CPU del processo nel ciclo di query | 22,267 ms | 22,172 ms | 22,918 ms | 23,055 ms | 25,089 ms | 0,996× | 1,011× |
| Picco RSS prima delle query | 8,469 MiB | 8,453 MiB | 8,719 MiB | 8,734 MiB | 6,984 MiB | 0,998× | 1,004× |
| Picco RSS fino alla fine delle query | 10,656 MiB | 10,875 MiB | 10,969 MiB | 11,297 MiB | 9,141 MiB | 1,021× | 1,030× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,000 MiB | 1,000× | 1,000× |

#### natural-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,230 ms | 3,233 ms | 3,439 ms | 3,450 ms | 3,555 ms | 0,996× | 1,003× |
| Query calda P50 | 2,777 ms | 2,772 ms | 2,907 ms | 2,886 ms | 3,178 ms | 1,006× | 0,995× |
| Query calda P95 | 2,848 ms | 2,844 ms | 2,977 ms | 2,939 ms | 3,220 ms | 1,006× | 0,994× |
| Somma delle durate delle query | 20,045 ms | 20,001 ms | 20,912 ms | 20,857 ms | 22,673 ms | 1,005× | 0,997× |
| Righe restituite/s | 2.692.431 | 2.698.320 | 2.580.872 | 2.587.667 | 2.380.355 | 0,995× | 1,003× |
| Preparazione durevole e chiusura | 47,227 ms | 46,594 ms | 58,210 ms | 59,225 ms | 24,013 ms | 0,967× | 1,028× |
| Riapertura | 214,25 µs | 211,42 µs | 214,54 µs | 210,88 µs | 461,33 µs | 0,968× | 0,986× |
| Ciclo di query compreso oracolo | 22,449 ms | 22,358 ms | 23,332 ms | 23,265 ms | 25,112 ms | 1,003× | 0,994× |
| CPU del processo nel ciclo di query | 22,134 ms | 22,049 ms | 23,026 ms | 22,974 ms | 25,122 ms | 1,003× | 0,994× |
| Picco RSS prima delle query | 8,469 MiB | 8,453 MiB | 8,688 MiB | 8,688 MiB | 7,016 MiB | 0,996× | 0,998× |
| Picco RSS fino alla fine delle query | 10,578 MiB | 10,844 MiB | 10,984 MiB | 11,281 MiB | 9,141 MiB | 1,021× | 1,028× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,000 MiB | 1,000× | 1,000× |

#### using-paged · 20.000 × 20.000 righe sorgente · 37.646 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 336,715 ms | 31,123 ms | 338,312 ms | 31,892 ms | 30,424 ms | 0,092× | 0,094× |
| Query calda P50 | 337,455 ms | 29,400 ms | 337,702 ms | 30,542 ms | 28,334 ms | 0,087× | 0,090× |
| Query calda P95 | 338,513 ms | 30,055 ms | 346,935 ms | 31,408 ms | 28,430 ms | 0,088× | 0,090× |
| Somma delle durate delle query | 1.685,653 ms | 149,785 ms | 1.700,259 ms | 154,804 ms | 143,462 ms | 0,088× | 0,092× |
| Righe restituite/s | 111.666 | 1.256.666 | 110.707 | 1.215.928 | 1.312.051 | 11,327× | 10,895× |
| Preparazione durevole e chiusura | 72,160 ms | 74,324 ms | 99,629 ms | 99,028 ms | 43,914 ms | 1,031× | 0,977× |
| Riapertura | 217,04 µs | 234,25 µs | 263,46 µs | 258,75 µs | 457,04 µs | 1,042× | 0,991× |
| Ciclo di query compreso oracolo | 1.694,200 ms | 158,253 ms | 1.708,706 ms | 163,276 ms | 152,195 ms | 0,093× | 0,096× |
| CPU del processo nel ciclo di query | 1.685,548 ms | 156,279 ms | 1.699,235 ms | 161,253 ms | 152,208 ms | 0,092× | 0,096× |
| Picco RSS prima delle query | 12,734 MiB | 12,734 MiB | 18,297 MiB | 18,312 MiB | 7,734 MiB | 0,996× | 1,001× |
| Picco RSS fino alla fine delle query | 24,141 MiB | 23,375 MiB | 28,109 MiB | 27,266 MiB | 21,094 MiB | 0,968× | 0,970× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 24,473 MiB | 7,578 MiB | 24,473 MiB | 7,578 MiB | 0,000 MiB | 0,310× | 0,310× |

#### natural-paged · 20.000 × 20.000 righe sorgente · 18.823 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 96,628 ms | 17,953 ms | 97,758 ms | 18,967 ms | 22,547 ms | 0,186× | 0,194× |
| Query calda P50 | 95,581 ms | 16,937 ms | 96,458 ms | 18,132 ms | 20,886 ms | 0,178× | 0,189× |
| Query calda P95 | 95,923 ms | 17,373 ms | 97,260 ms | 18,358 ms | 21,233 ms | 0,181× | 0,188× |
| Somma delle durate delle query | 479,302 ms | 86,129 ms | 484,994 ms | 91,845 ms | 106,393 ms | 0,180× | 0,189× |
| Righe restituite/s | 196.358 | 1.092.720 | 194.054 | 1.024.716 | 884.595 | 5,547× | 5,281× |
| Preparazione durevole e chiusura | 70,321 ms | 72,778 ms | 98,992 ms | 99,422 ms | 44,163 ms | 1,033× | 1,004× |
| Riapertura | 229,83 µs | 225,33 µs | 255,58 µs | 268,46 µs | 445,29 µs | 0,996× | 1,002× |
| Ciclo di query compreso oracolo | 483,786 ms | 90,267 ms | 489,173 ms | 95,963 ms | 110,994 ms | 0,187× | 0,196× |
| CPU del processo nel ciclo di query | 477,722 ms | 88,451 ms | 483,601 ms | 94,166 ms | 111,005 ms | 0,186× | 0,195× |
| Picco RSS prima delle query | 12,750 MiB | 12,703 MiB | 18,312 MiB | 18,312 MiB | 7,750 MiB | 0,996× | 1,000× |
| Picco RSS fino alla fine delle query | 20,328 MiB | 18,516 MiB | 24,375 MiB | 22,797 MiB | 13,766 MiB | 0,910× | 0,935× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 15,117 MiB | 6,855 MiB | 15,117 MiB | 6,855 MiB | 0,000 MiB | 0,453× | 0,453× |

#### on-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 298,38 µs | 263,83 µs | 441,12 µs | 416,08 µs | 80,50 µs | 0,919× | 0,943× |
| Query calda P50 | 59,46 µs | 55,71 µs | 50,67 µs | 50,83 µs | 24,54 µs | 1,030× | 1,003× |
| Query calda P95 | 73,33 µs | 64,29 µs | 72,83 µs | 63,50 µs | 35,42 µs | 1,047× | 0,877× |
| Somma delle durate delle query | 2,233 ms | 2,015 ms | 2,135 ms | 2,116 ms | 906,88 µs | 1,021× | 0,960× |
| Righe restituite/s | 214.917 | 238.258 | 224.789 | 226.790 | 529.290 | 0,980× | 1,042× |
| Preparazione durevole e chiusura | 45,014 ms | 44,390 ms | 57,772 ms | 57,458 ms | 21,072 ms | 0,989× | 1,001× |
| Riapertura | 284,08 µs | 243,46 µs | 287,38 µs | 285,67 µs | 507,58 µs | 0,965× | 1,012× |
| Ciclo di query compreso oracolo | 2,272 ms | 2,049 ms | 2,169 ms | 2,149 ms | 945,71 µs | 1,021× | 0,962× |
| CPU del processo nel ciclo di query | 2,282 ms | 2,065 ms | 2,199 ms | 2,173 ms | 954,00 µs | 1,019× | 0,953× |
| Picco RSS prima delle query | 7,203 MiB | 7,203 MiB | 7,609 MiB | 7,625 MiB | 6,609 MiB | 1,000× | 0,996× |
| Picco RSS fino alla fine delle query | 8,047 MiB | 8,000 MiB | 8,578 MiB | 8,578 MiB | 6,828 MiB | 0,990× | 0,995× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

#### on-selective · 1.024 × 1.024 righe sorgente · 963 coppie risultanti

3 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 984,83 µs | 1,011 ms | 1,115 ms | 1,146 ms | 1,098 ms | 1,006× | 1,043× |
| Query calda P50 | 732,62 µs | 730,50 µs | 816,88 µs | 829,29 µs | 955,12 µs | 0,994× | 1,008× |
| Query calda P95 | 746,42 µs | 762,79 µs | 850,96 µs | 870,50 µs | 963,75 µs | 1,012× | 1,024× |
| Somma delle durate delle query | 2,474 ms | 2,483 ms | 2,785 ms | 2,846 ms | 3,023 ms | 1,016× | 1,019× |
| Righe restituite/s | 1.167.764 | 1.163.317 | 1.037.265 | 1.015.079 | 955.607 | 0,984× | 0,981× |
| Preparazione durevole e chiusura | 47,268 ms | 45,050 ms | 57,695 ms | 58,434 ms | 21,997 ms | 0,978× | 1,025× |
| Riapertura | 243,96 µs | 240,42 µs | 250,21 µs | 275,83 µs | 472,96 µs | 0,931× | 0,964× |
| Ciclo di query compreso oracolo | 2,625 ms | 2,634 ms | 2,937 ms | 3,005 ms | 3,158 ms | 1,015× | 1,021× |
| CPU del processo nel ciclo di query | 2,634 ms | 2,643 ms | 2,948 ms | 3,014 ms | 3,167 ms | 1,014× | 1,020× |
| Picco RSS prima delle query | 7,859 MiB | 7,859 MiB | 8,641 MiB | 8,672 MiB | 6,891 MiB | 0,998× | 1,002× |
| Picco RSS fino alla fine delle query | 8,938 MiB | 8,953 MiB | 9,688 MiB | 9,969 MiB | 7,344 MiB | 0,998× | 1,029× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

#### on-skew · 512 × 256 righe sorgente · 15.392 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,979 ms | 3,844 ms | 3,840 ms | 3,917 ms | 5,734 ms | 0,991× | 1,003× |
| Query calda P50 | 3,192 ms | 3,195 ms | 3,235 ms | 3,275 ms | 5,217 ms | 0,996× | 1,012× |
| Query calda P95 | 3,236 ms | 3,267 ms | 3,386 ms | 3,423 ms | 5,298 ms | 0,999× | 1,049× |
| Somma delle durate delle query | 16,764 ms | 16,778 ms | 17,097 ms | 17,268 ms | 26,765 ms | 0,992× | 1,010× |
| Righe restituite/s | 4.590.870 | 4.586.868 | 4.501.440 | 4.456.702 | 2.875.442 | 1,008× | 0,990× |
| Preparazione durevole e chiusura | 44,413 ms | 42,400 ms | 57,965 ms | 57,462 ms | 22,017 ms | 0,979× | 1,001× |
| Riapertura | 232,71 µs | 217,62 µs | 215,62 µs | 209,12 µs | 466,00 µs | 1,002× | 0,980× |
| Ciclo di query compreso oracolo | 20,035 ms | 20,066 ms | 20,338 ms | 20,782 ms | 30,220 ms | 0,991× | 1,024× |
| CPU del processo nel ciclo di query | 19,797 ms | 19,866 ms | 20,160 ms | 20,529 ms | 30,229 ms | 0,993× | 1,018× |
| Picco RSS prima delle query | 7,828 MiB | 7,875 MiB | 8,438 MiB | 8,422 MiB | 6,828 MiB | 1,008× | 0,998× |
| Picco RSS fino alla fine delle query | 11,922 MiB | 12,000 MiB | 12,156 MiB | 12,359 MiB | 11,094 MiB | 1,005× | 1,012× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,000 MiB | 1,000× | 1,000× |

