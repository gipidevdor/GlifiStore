# V3 · Commit, JOIN, chiavi composte e spazio fisico

607 osservazioni verificate. La matrice generale comprende 355 osservazioni in 25 profili. Ogni prova dedicata ha un proprio intervallo di misura e un proprio controllo del risultato.

- [Bulk consumption](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/bulk-consumption-results.md)
- [Grouped join](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-results.md)
- [Pair canonical](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-results.md)
- [Pair](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-results.md)
- [Pair retained checkpoint](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-results.md)
- [Sparse release](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-results.md)

[Metodo, verifiche e limiti](README.md)


355 osservazioni indipendenti accettate in 25 profili completi.
Revisione di base `96df6ca639d4dd1dd84b3ba636d48eabe1f3564f`. Manifesto candidato `b2c47858800001c14113baaeab484471267455723078d84a5657310186d4fb89`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 449.463,75 → 448.254,51 | 0.999× [0.992, 1.016] | 355.622,42 → 363.262,78 | 1.013× [1.006, 1.041] | 360.391,56 |
| Lettura completata · P50 | µs | 18,416 → 18,416 | 1.007× [0.986, 1.011] | 25,167 → 25,417 | 1.006× [1.001, 1.010] | 15,083 |
| Lettura completata · P99 | µs | 59,042 → 55,417 | 0.944× [0.931, 1.005] | 90,042 → 92,625 | 1.047× [0.919, 1.052] | 81,750 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 708,74 → 709,63 | 1.002× [0.997, 1.005] | 726,33 → 740,76 | 1.020× [0.997, 1.032] | 620,04 |
| Picco RSS del processo a fine telemetria | MiB | 11,172 → 11,062 | 0.990× [0.983, 0.994] | 12,609 → 12,422 | 0.988× [0.985, 0.991] | 8,188 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 200,60 → 182,10 | 0.908× [0.907, 0.944] | 178,16 → 178,20 | 1.000× [0.866, 1.011] | 251,52 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.604,78 → 1.456,77 | 0.908× [0.907, 0.944] | 1.425,31 → 1.425,58 | 1.000× [0.866, 1.011] | 2.012,14 |
| Letture completate | op/s | 1.494,37 → 1.349,05 | 0.903× [0.903, 0.940] | 1.341,50 → 1.333,87 | 0.994× [0.861, 1.011] | 1.807,33 |
| Scrittura completata · P95 | ms | 14,990 → 15,069 | 1.005× [0.997, 1.069] | 15,088 → 14,912 | 1.000× [0.931, 1.001] | 4,062 |
| Lettura completata · P99 | µs | 366,500 → 353,375 | 0.988× [0.811, 1.202] | 446,250 → 491 | 1.189× [0.838, 1.351] | 138,875 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 13,25 → 16,10 | 1.326× [0.958, 1.416] | 18,31 → 18,97 | 1.022× [1.011, 1.309] | 7,69 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 10,797 | 0.986× [0.981, 0.990] | 12,078 → 12,078 | 0.997× [0.991, 1.003] | 7,750 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 352.655,0 → 338.606,4 | 0.978× [0.948, 1.001] | 344.964,0 → 352.735,9 | 1.001× [0.994, 1.030] | 312.337,8 |
| Commit e checkpoint | ms | 559,596 → 359,284 | 0.642× [0.641, 0.647] | 556,669 → 349,111 | 0.625× [0.601, 0.660] | 116,066 |
| Righe durevoli | righe/s | 293.827,0 → 301.880,8 | 1.041× [1.014, 1.061] | 289.249,1 → 312.266,9 | 1.069× [1.059, 1.086] | 301.451,4 |
| Righe, tutte le fasi previste | righe/s | 293.827,0 → 301.880,8 | 1.041× [1.014, 1.061] | 218.934,1 → 232.004,6 | 1.047× [1.043, 1.065] | 301.451,4 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,374 → 2,374 | 1.000× [1.000, 1.000] | 4,580 → 4,580 | 1.000× [0.982, 1.012] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,859 |
| Riapertura | ms | 0,378 → 0,393 | 1.040× [1.037, 1.324] | 0,383 → 0,374 | 0.997× [0.802, 1.070] | 1,041 |
| SUM filtrata · prima chiamata | ms | 86,776 → 85,152 | 0.982× [0.977, 0.988] | 82,546 → 81,576 | 1.002× [0.988, 1.025] | 58,007 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 129,250 → 128 | 0.990× [0.921, 1.193] | 337,708 → 297,167 | 0.910× [0.791, 0.927] | 167,375 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 → 2,250 | 0.900× [0.813, 1.000] | 2,333 → 2,334 | 1.018× [0.947, 1.037] | 20,792 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 10,686 → 10,719 | 1.004× [0.988, 1.047] | 13,399 → 13,180 | 0.984× [0.923, 1.010] | 10,678 |
| Ordinamento non indicizzato · P50 | ms | 23,081 → 22,875 | 0.992× [0.982, 1.000] | 25,522 → 25,155 | 0.992× [0.979, 0.997] | 33,462 |
| JOIN e aggregazione · P50 | ms | 20,296 → 17,824 | 0.883× [0.844, 0.895] | 22,955 → 20,042 | 0.873× [0.845, 0.883] | 23,557 |
| JOIN di tre tabelle · P50 | µs | 82,417 → 80,709 | 0.992× [0.804, 1.103] | 111,625 → 118 | 1.140× [0.822, 1.221] | 39,375 |
| Funzione finestra di rango · P50 | µs | 97,750 → 98,792 | 1.016× [0.951, 1.034] | 125,875 → 131,292 | 1.001× [0.994, 1.055] | 119,250 |
| Picco RSS del processo a fine telemetria | MiB | 37,594 → 37,391 | 0.995× [0.994, 0.997] | 37,734 → 37,734 | 1.000× [0.998, 1.001] | 26,531 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 6,615 → 4,590 | 0.694× [0.694, 0.694] | 5,344 → 5,167 | 0.967× [0.967, 0.967] | 6,685 |
| Durata totale della scansione | ms | 410,078 → 412,283 | 1.005× [1.005, 1.005] | 399,063 → 383,896 | 0.962× [0.962, 0.962] | 427,907 |
| Lettura logica con aperture e verifica | GiB/s | 2,439 → 2,426 | 0.995× [0.995, 0.995] | 2,506 → 2,605 | 1.040× [1.040, 1.040] | 2,337 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 57,203 → 56,578 | 0.989× [0.989, 0.989] | 56,500 → 60,234 | 1.066× [1.066, 1.066] | 45,750 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,752 → 2,752 | 1.000× [1.000, 1.000] | 2,756 → 2,748 | 0.997× [0.997, 0.997] | 7,228 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,250 → 0,333 | 1.332× [1.164, 1.606] | 0,209 → 0,209 | 1.000× [0.836, 1.196] | 10,792 |
| Operazioni completate (totale) | op/s | 139.725,25 → 139.871,60 | 1.002× [1.001, 1.002] | 80.016,65 → 79.907,41 | 0.986× [0.983, 0.999] | 248.896,25 |
| Letture completate | op/s | 139.725,25 → 139.871,60 | 1.002× [1.001, 1.002] | 80.016,65 → 79.907,41 | 0.986× [0.983, 0.999] | 248.896,25 |
| Lettura completata · frequenza di servizio | op/s | 144.046,49 → 143.886,75 | 0.999× [0.998, 1.002] | 81.520,12 → 81.152,08 | 0.987× [0.984, 0.995] | 263.396,16 |
| Preparazione | ms | 28,134 → 28,027 | 0.947× [0.922, 1.038] | 48,565 → 46,939 | 0.967× [0.944, 0.977] | 19,304 |
| Durata totale del carico | ms | 1,832 → 1,830 | 0.998× [0.998, 0.999] | 3,199 → 3,204 | 1.014× [1.001, 1.017] | 1,029 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,333 → 11,312 | 0.998× [0.994, 1.000] | 18,916 → 19,480 | 1.032× [0.984, 1.070] | 3,667 |
| Lettura completata · P95 | µs | 13,958 → 13,959 | 0.976× [0.968, 1.072] | 26,417 → 26,125 | 0.984× [0.973, 1.003] | 4,042 |
| Lettura completata · P99 | µs | 20,500 → 22,167 | 1.102× [1.049, 1.165] | 39,500 → 39,375 | 0.997× [0.997, 1.001] | 6,958 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,958 | 1.046× [1.046, 1.095] | 0,916 → 0,958 | 1.046× [1.046, 1.046] | 3,459 |
| Lettura completata · massimo dei campioni | µs | 38,416 → 34,667 | 0.932× [0.749, 1.132] | 72,083 → 76,625 | 1.123× [0.987, 1.162] | 17,083 |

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
| Picco RSS | MiB | 9,656 → 9,469 | 0.981× [0.977, 0.981] | 10,062 → 9,875 | 0.981× [0.981, 0.984] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1100 → 1,0515 | 0.995× [0.946, 1.001] | 1,0989 → 1,0526 | 0.994× [0.958, 0.996] | 1,3769 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1 → 2 | 2.000× [1.000, 2.000] | 2 → 2 | 1.000× [1.000, 2.000] | 1 |
| CPU di sistema | µs | 419 → 404 | 0.983× [0.951, 0.995] | 347 → 335 | 0.951× [0.944, 1.065] | 322 |
| CPU totale | ms | 1,865 → 1,854 | 0.994× [0.992, 0.996] | 3,221 → 3,230 | 1.012× [0.999, 1.017] | 1,052 |
| CPU utente | ms | 1,454 → 1,449 | 0.997× [0.995, 1.007] | 2,884 → 2,897 | 1.011× [1.005, 1.020] | 0,730 |
| Occupazione CPU del processo | % | 101,82 → 101,31 | 0.995× [0.995, 0.998] | 100,99 → 100,73 | 0.998× [0.997, 1.000] | 102,28 |
| RSS corrente a fine telemetria | MiB | 9,578 → 9,391 | 0.980× [0.977, 0.980] | 9,953 → 9,766 | 0.981× [0.981, 0.984] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,033 → 1,925 | 0.993× [0.945, 0.998] | 3,486 → 3,398 | 1.008× [0.959, 1.013] | 1,422 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 20 → 18 | 0.900× [0.857, 0.944] | 24 → 24 | 1.000× [0.960, 1.143] | 3 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,656 → 9,469 | 0.981× [0.977, 0.981] | 10,062 → 9,875 | 0.981× [0.981, 0.984] | 6,875 |
| Intervallo wall della telemetria | ms | 1,832 → 1,830 | 0.998× [0.998, 0.999] | 3,199 → 3,204 | 1.014× [1.001, 1.017] | 1,029 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,208 → 0,334 | 1.606× [0.997, 4.207] | 0,209 → 0,208 | 0.995× [0.995, 1.164] | 12,500 |
| Operazioni completate (totale) | op/s | 246.252,47 → 243.138,92 | 0.987× [0.977, 0.998] | 152.835,82 → 152.828,25 | 0.998× [0.984, 1.006] | 336.842,11 |
| Letture completate | op/s | 246.252,47 → 243.138,92 | 0.987× [0.977, 0.998] | 152.835,82 → 152.828,25 | 0.998× [0.984, 1.006] | 336.842,11 |
| Lettura completata · frequenza di servizio | op/s | 127.000,35 → 125.002,29 | 0.995× [0.978, 0.995] | 78.052,16 → 78.151,01 | 1.003× [0.980, 1.007] | 183.973,80 |
| Preparazione | ms | 27,507 → 28,201 | 1.025× [0.958, 1.026] | 46,143 → 45,403 | 0.953× [0.947, 0.984] | 19,418 |
| Durata totale del carico | ms | 2,079 → 2,106 | 1.013× [1.002, 1.024] | 3,350 → 3,350 | 1.002× [0.994, 1.017] | 1,520 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,646 → 12,583 | 0.993× [0.980, 1.028] | 21,292 → 21,500 | 1.010× [0.995, 1.023] | 4,208 |
| Lettura completata · P95 | µs | 15,958 → 16,792 | 1.041× [1.023, 1.052] | 26,458 → 25,917 | 0.987× [0.955, 1.019] | 11,167 |
| Lettura completata · P99 | µs | 24,375 → 24,041 | 0.836× [0.804, 1.082] | 41,333 → 41,083 | 0.891× [0.828, 1.109] | 15,917 |
| Lettura completata · minimo dei campioni | µs | 0,916 → 0,958 | 1.046× [0.958, 1.046] | 0,916 → 0,958 | 1.001× [0.958, 1.046] | 2,291 |
| Lettura completata · massimo dei campioni | µs | 80,542 → 80,334 | 0.997× [0.942, 1.052] | 114,042 → 112,791 | 0.986× [0.976, 1.033] | 29,625 |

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
| Picco RSS | MiB | 9,812 → 9,625 | 0.979× [0.978, 0.990] | 10,375 → 10,234 | 0.988× [0.980, 0.991] | 7,047 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,7527 → 2,0076 | 1.145× [0.977, 1.420] | 1,0858 → 2,0988 | 1.951× [1.007, 2.057] | 1,9693 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7 → 7 | 1.000× [1.000, 1.143] | 6 → 5 | 0.833× [0.667, 1.000] | 88 |
| CPU di sistema | ms | 1,037 → 1,051 | 0.978× [0.966, 1.036] | 0,720 → 0,733 | 1.018× [0.891, 1.059] | 0,951 |
| CPU totale | ms | 4,159 → 4,198 | 1.007× [1.004, 1.023] | 6,682 → 6,688 | 1.000× [0.991, 1.022] | 2,817 |
| CPU utente | ms | 3,108 → 3,152 | 1.019× [1.013, 1.020] | 5,954 → 5,975 | 1.004× [0.998, 1.018] | 1,866 |
| Occupazione CPU del processo | % | 200,03 → 199,64 | 0.999× [0.994, 1.002] | 199,17 → 198,91 | 0.998× [0.997, 1.006] | 186,64 |
| RSS corrente a fine telemetria | MiB | 9,625 → 9,438 | 0.979× [0.977, 0.990] | 10,156 → 10,016 | 0.988× [0.980, 0.991] | 7 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 3,679 → 4,238 | 1.148× [0.989, 1.454] | 3,629 → 7,098 | 1.956× [1.001, 2.091] | 2,992 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 30 → 30 | 1.036× [1.000, 1.067] | 40 → 45 | 1.100× [1.045, 1.125] | 9 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,812 → 9,625 | 0.979× [0.978, 0.990] | 10,375 → 10,234 | 0.988× [0.980, 0.991] | 7,047 |
| Intervallo wall della telemetria | ms | 2,079 → 2,106 | 1.013× [1.002, 1.024] | 3,350 → 3,350 | 1.002× [0.994, 1.017] | 1,520 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,291 → 0,333 | 1.168× [1.144, 2.568] | 0,291 → 0,209 | 0.715× [0.628, 1.606] | 10,083 |
| Operazioni completate (totale) | op/s | 421.833,16 → 430.870,71 | 1.021× [0.986, 1.044] | 279.596,78 → 279.631,75 | 1.014× [0.968, 1.070] | 432.554,09 |
| Letture completate | op/s | 421.833,16 → 430.870,71 | 1.021× [0.986, 1.044] | 279.596,78 → 279.631,75 | 1.014× [0.968, 1.070] | 432.554,09 |
| Lettura completata · frequenza di servizio | op/s | 109.999,49 → 111.236,81 | 1.008× [0.992, 1.045] | 73.343,66 → 72.453,61 | 0.994× [0.979, 1.036] | 114.761,54 |
| Preparazione | ms | 28,621 → 26,761 | 0.933× [0.912, 0.935] | 45,588 → 44,216 | 0.987× [0.936, 1.010] | 17,983 |
| Durata totale del carico | ms | 2,428 → 2,377 | 0.979× [0.958, 1.014] | 3,662 → 3,662 | 0.986× [0.934, 1.033] | 2,367 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,667 → 13,625 | 0.997× [0.970, 1.014] | 22,188 → 22,229 | 1.006× [0.990, 1.008] | 6,833 |
| Lettura completata · P95 | µs | 18,542 → 18,292 | 0.989× [0.944, 0.993] | 27,166 → 27,792 | 1.005× [0.960, 1.023] | 20,333 |
| Lettura completata · P99 | µs | 28,500 → 27,375 | 0.997× [0.848, 1.075] | 63,167 → 63,959 | 1.051× [1.013, 1.065] | 29,250 |
| Lettura completata · minimo dei campioni | µs | 1,083 → 1,083 | 1.000× [0.885, 1.040] | 0,958 → 1,083 | 1.130× [1.088, 1.173] | 2,458 |
| Lettura completata · massimo dei campioni | µs | 85,334 → 91,125 | 1.072× [1.068, 1.079] | 123,542 → 131,125 | 1.061× [1.001, 1.082] | 48,875 |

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
| Picco RSS | MiB | 10,297 → 10,047 | 0.977× [0.976, 0.979] | 11,078 → 10,906 | 0.984× [0.982, 0.990] | 7,484 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,9248 → 3,9695 | 1.012× [0.974, 1.040] | 4,0454 → 4,0750 | 1.014× [0.981, 1.048] | 3,4410 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 39 → 37 | 0.949× [0.775, 1.323] | 20 → 22 | 1.059× [0.897, 1.100] | 625 |
| CPU di sistema | ms | 2,451 → 2,431 | 0.985× [0.981, 1.002] | 1,606 → 1,617 | 0.996× [0.974, 1.007] | 3,405 |
| CPU totale | ms | 9,523 → 9,384 | 0.987× [0.959, 1.006] | 14,189 → 14,310 | 1.003× [0.965, 1.020] | 7,579 |
| CPU utente | ms | 7,032 → 6,952 | 0.989× [0.950, 1.007] | 12,583 → 12,685 | 1.004× [0.964, 1.021] | 4,180 |
| Occupazione CPU del processo | % | 392,65 → 394,04 | 1.001× [0.992, 1.008] | 387,42 → 390,77 | 1.017× [0.988, 1.032] | 320,15 |
| RSS corrente a fine telemetria | MiB | 9,891 → 9,641 | 0.976× [0.975, 0.978] | 10,641 → 10,469 | 0.984× [0.981, 0.990] | 7,391 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,339 → 9,231 | 0.991× [0.988, 0.996] | 14,816 → 14,901 | 1.000× [0.979, 1.013] | 8,146 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 57 → 57 | 1.019× [1.000, 1.035] | 82 → 88 | 1.049× [1.035, 1.099] | 22 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,297 → 10,047 | 0.977× [0.976, 0.979] | 11,078 → 10,906 | 0.984× [0.982, 0.990] | 7,484 |
| Intervallo wall della telemetria | ms | 2,428 → 2,377 | 0.979× [0.958, 1.014] | 3,662 → 3,662 | 0.986× [0.934, 1.033] | 2,367 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0,292 → 0,250 | 1.000× [0.712, 1.284] | 0,291 → 0,292 | 0.877× [0.859, 1.500] | 10,625 |
| Operazioni completate (totale) | op/s | 449.463,75 → 448.254,51 | 0.999× [0.992, 1.016] | 355.622,42 → 363.262,78 | 1.013× [1.006, 1.041] | 360.391,56 |
| Letture completate | op/s | 449.463,75 → 448.254,51 | 0.999× [0.992, 1.016] | 355.622,42 → 363.262,78 | 1.013× [1.006, 1.041] | 360.391,56 |
| Lettura completata · frequenza di servizio | op/s | 59.020,72 → 59.145,81 | 0.994× [0.989, 1.019] | 47.929,09 → 47.739,42 | 0.996× [0.994, 1.006] | 47.555,10 |
| Preparazione | ms | 28,395 → 27,547 | 0.963× [0.952, 1.079] | 46,860 → 43,942 | 0.935× [0.913, 1.006] | 18,415 |
| Durata totale del carico | ms | 4,557 → 4,569 | 1.001× [0.984, 1.008] | 5,759 → 5,638 | 0.987× [0.961, 0.994] | 5,683 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,416 → 18,416 | 1.007× [0.986, 1.011] | 25,167 → 25,417 | 1.006× [1.001, 1.010] | 15,083 |
| Lettura completata · P95 | µs | 38,792 → 39,500 | 1.018× [0.980, 1.073] | 47,833 → 48,208 | 0.999× [0.979, 1.029] | 58,083 |
| Lettura completata · P99 | µs | 59,042 → 55,417 | 0.944× [0.931, 1.005] | 90,042 → 92,625 | 1.047× [0.919, 1.052] | 81,750 |
| Lettura completata · minimo dei campioni | µs | 1,041 → 1,083 | 1.040× [0.862, 1.125] | 1,083 → 1,083 | 1.115× [0.893, 1.129] | 2,333 |
| Lettura completata · massimo dei campioni | µs | 181,834 → 181,791 | 0.980× [0.967, 1.005] | 238,167 → 233,208 | 1.045× [0.953, 1.112] | 131 |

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
| Picco RSS | MiB | 11,172 → 11,062 | 0.990× [0.983, 0.994] | 12,609 → 12,422 | 0.988× [0.985, 0.991] | 8,188 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3700 → 4,3795 | 1.004× [0.995, 1.004] | 4,8940 → 4,9504 | 1.012× [0.985, 1.023] | 3,2821 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 768 → 839 | 1.092× [0.928, 1.148] | 475 → 504 | 0.968× [0.897, 1.091] | 1.822 |
| CPU di sistema | ms | 12,087 → 12,320 | 1.038× [0.972, 1.038] | 8,930 → 8,830 | 0.989× [0.958, 1.012] | 23,036 |
| CPU totale | ms | 32,373 → 32,285 | 1.002× [0.989, 1.005] | 41,829 → 42,033 | 0.992× [0.991, 1.007] | 35,235 |
| CPU utente | ms | 20,267 → 20,062 | 0.985× [0.981, 1.000] | 32,899 → 33,277 | 1.001× [0.986, 1.011] | 12,049 |
| Occupazione CPU del processo | % | 708,74 → 709,63 | 1.002× [0.997, 1.005] | 726,33 → 740,76 | 1.020× [0.997, 1.032] | 620,04 |
| RSS corrente a fine telemetria | MiB | 10,328 → 10,234 | 0.991× [0.985, 0.994] | 11,734 → 11,547 | 0.987× [0.984, 0.988] | 8,047 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,074 → 20,009 | 0.996× [0.988, 1.011] | 28,382 → 27,981 | 0.983× [0.979, 0.998] | 18,684 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 113 → 115 | 1.018× [0.917, 1.073] | 181 → 181 | 1.006× [0.989, 1.034] | 43 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,172 → 11,062 | 0.990× [0.983, 0.994] | 12,609 → 12,422 | 0.988× [0.985, 0.991] | 8,188 |
| Intervallo wall della telemetria | ms | 4,557 → 4,569 | 1.001× [0.984, 1.008] | 5,759 → 5,638 | 0.987× [0.961, 0.994] | 5,683 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,773 → 9,952 | 0.836× [0.791, 1.006] | 11,768 → 11,742 | 0.993× [0.923, 1.111] | 3,347 |
| Operazioni completate (totale) | op/s | 378,88 → 372,22 | 0.982× [0.944, 0.988] | 364,59 → 376,92 | 1.040× [0.917, 1.149] | 517,27 |
| Operazioni completate, checkpoint finale incluso | op/s | 356,29 → 350,27 | 0.983× [0.963, 0.999] | 341,69 → 352,49 | 1.043× [0.916, 1.139] | 504,30 |
| Scritture completate, checkpoint finale incluso | op/s | 178,14 → 175,13 | 0.983× [0.963, 0.999] | 170,84 → 176,25 | 1.043× [0.916, 1.139] | 252,15 |
| Letture completate | op/s | 189,44 → 186,11 | 0.982× [0.944, 0.988] | 182,30 → 188,46 | 1.040× [0.917, 1.149] | 258,63 |
| Lettura completata · frequenza di servizio | op/s | 42.714,11 → 50.693,15 | 1.056× [0.893, 1.189] | 36.119,18 → 34.394,73 | 0.974× [0.952, 1.175] | 180.576,72 |
| Preparazione | ms | 30,496 → 26,977 | 0.898× [0.840, 1.032] | 49,789 → 46,907 | 0.943× [0.942, 0.950] | 20,991 |
| Durata totale del carico | ms | 168,919 → 171,942 | 1.018× [1.012, 1.059] | 175,539 → 169,798 | 0.961× [0.870, 1.090] | 123,727 |
| Scritture completate | op/s | 189,44 → 186,11 | 0.982× [0.944, 0.988] | 182,30 → 188,46 | 1.040× [0.917, 1.149] | 258,63 |
| Scrittura completata · frequenza di servizio | op/s | 189,56 → 186,19 | 0.982× [0.945, 0.988] | 182,37 → 188,54 | 1.040× [0.917, 1.149] | 258,74 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 16,062 → 13,875 | 0.988× [0.859, 1.014] | 21,875 → 25,542 | 1.019× [0.878, 1.186] | 4,042 |
| Lettura completata · P95 | µs | 109,625 → 94,417 | 0.904× [0.861, 1.133] | 109,209 → 124,833 | 1.031× [0.884, 1.143] | 10,625 |
| Lettura completata · minimo dei campioni | µs | 1,458 → 1,250 | 0.943× [0.833, 0.961] | 1,375 → 1,208 | 0.912× [0.879, 1.000] | 3,750 |
| Lettura completata · massimo dei campioni | µs | 326,042 → 292,167 | 0.919× [0.818, 1.329] | 326,333 → 327,708 | 1.012× [0.828, 1.030] | 33,792 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,443 → 4,076 | 0.982× [0.918, 1.009] | 4,933 → 4,050 | 1.001× [0.801, 1.027] | 3,970 |
| Scrittura completata · P95 | ms | 14,936 → 15,978 | 1.070× [1.001, 1.072] | 15,025 → 15,984 | 1.000× [0.997, 1.121] | 4,040 |
| Scrittura completata · minimo dei campioni | ms | 2,964 → 3,039 | 1.020× [1.015, 1.025] | 2,961 → 3,017 | 1.019× [1.002, 1.024] | 3,037 |
| Scrittura completata · massimo dei campioni | ms | 14,999 → 16,024 | 1.067× [1.001, 1.133] | 17,009 → 16,025 | 0.999× [0.883, 1.000] | 7,689 |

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
| Picco RSS | MiB | 10,234 → 10,016 | 0.974× [0.971, 1.000] | 10,562 → 10,391 | 0.969× [0.908, 0.984] | 6,984 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0229 → 0,0298 | 0.985× [0.466, 1.301] | 0,0221 → 0,0352 | 1.191× [0.475, 4.024] | 0,0187 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 205 → 204 | 1.000× [0.986, 1.015] | 203 → 204 | 1.005× [0.995, 1.005] | 140 |
| CPU di sistema | ms | 14,255 → 13,024 | 1.056× [0.914, 1.924] | 14,474 → 12,074 | 0.922× [0.443, 1.813] | 4,745 |
| CPU totale | ms | 25,108 → 23,095 | 1.036× [0.920, 1.829] | 25,672 → 21,321 | 0.918× [0.478, 1.722] | 5,444 |
| CPU utente | ms | 10,853 → 10,071 | 1.010× [0.928, 1.717] | 11,198 → 9,247 | 0.914× [0.526, 1.615] | 0,699 |
| Occupazione CPU del processo | % | 14,86 → 13,57 | 1.024× [0.904, 1.727] | 14,28 → 12,56 | 0.955× [0.549, 1.579] | 4,47 |
| RSS corrente a fine telemetria | MiB | 10,062 → 9,844 | 0.974× [0.970, 1.000] | 10,391 → 10,219 | 0.968× [0.907, 0.983] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 22,015 → 21,628 | 0.982× [0.944, 0.988] | 21,185 → 21,901 | 1.040× [0.917, 1.149] | 3,568 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 3,865 → 5,120 | 0.997× [0.494, 1.325] | 3,975 → 5,977 | 1.145× [0.517, 3.503] | 2,282 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 59 → 57 | 0.932× [0.919, 1.319] | 51 → 64 | 1.200× [1.020, 1.255] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,234 → 10,016 | 0.974× [0.971, 1.000] | 10,562 → 10,391 | 0.969× [0.908, 0.984] | 6,984 |
| Intervallo wall della telemetria | ms | 168,919 → 171,942 | 1.018× [1.012, 1.059] | 175,539 → 169,798 | 0.961× [0.870, 1.090] | 123,727 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 10,839 → 11,503 | 1.008× [0.997, 1.072] | 11,818 → 11,706 | 0.990× [0.886, 0.995] | 4,294 |
| Operazioni completate (totale) | op/s | 771,01 → 771,53 | 1.005× [0.960, 1.072] | 771,41 → 753,47 | 0.977× [0.946, 1.006] | 997,62 |
| Operazioni completate, checkpoint finale incluso | op/s | 720,50 → 724,33 | 1.005× [0.962, 1.062] | 720,25 → 704,80 | 0.979× [0.958, 1.006] | 965,32 |
| Scritture completate, checkpoint finale incluso | op/s | 180,12 → 181,08 | 1.005× [0.962, 1.062] | 180,06 → 176,20 | 0.979× [0.958, 1.006] | 241,33 |
| Letture completate | op/s | 578,26 → 578,65 | 1.005× [0.960, 1.072] | 578,56 → 565,10 | 0.977× [0.946, 1.006] | 748,22 |
| Lettura completata · frequenza di servizio | op/s | 44.058,65 → 38.625,46 | 0.877× [0.804, 1.214] | 32.990,22 → 31.320,94 | 0.969× [0.744, 0.984] | 88.221,35 |
| Preparazione | ms | 30,833 → 28,899 | 0.937× [0.877, 0.994] | 48,890 → 47,636 | 0.948× [0.941, 1.074] | 21,252 |
| Durata totale del carico | ms | 166,016 → 165,904 | 0.995× [0.933, 1.041] | 165,930 → 169,881 | 1.024× [0.994, 1.057] | 128,305 |
| Scritture completate | op/s | 192,75 → 192,88 | 1.005× [0.960, 1.072] | 192,85 → 188,37 | 0.977× [0.946, 1.006] | 249,41 |
| Scrittura completata · frequenza di servizio | op/s | 192,87 → 193,00 | 1.005× [0.960, 1.072] | 192,97 → 188,52 | 0.977× [0.947, 1.006] | 249,54 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 16,376 → 18,312 | 1.118× [0.822, 1.190] | 25,688 → 26,646 | 1.037× [0.989, 1.399] | 8,042 |
| Lettura completata · P95 | µs | 98,917 → 97,209 | 0.983× [0.754, 1.218] | 128,292 → 149,958 | 1.128× [1.060, 1.317] | 26,542 |
| Lettura completata · minimo dei campioni | µs | 1,250 → 1,416 | 1.133× [0.883, 1.234] | 1,166 → 1,333 | 1.142× [1.000, 1.583] | 3 |
| Lettura completata · massimo dei campioni | µs | 272,667 → 315 | 1.155× [0.854, 1.330] | 352,583 → 361,291 | 1.016× [0.986, 1.312] | 54,292 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 4,071 → 4,036 | 0.987× [0.981, 1.001] | 4,512 → 4,117 | 0.994× [0.904, 1.024] | 3,992 |
| Scrittura completata · P95 | ms | 14,985 → 14,986 | 1.000× [0.982, 1.020] | 15,818 → 15,049 | 1.003× [0.936, 1.009] | 4,130 |
| Scrittura completata · minimo dei campioni | ms | 3,035 → 2,986 | 0.990× [0.984, 0.992] | 2,979 → 2,969 | 0.997× [0.976, 1.031] | 2,978 |
| Scrittura completata · massimo dei campioni | ms | 15,115 → 16,094 | 1.067× [1.050, 1.412] | 16,920 → 16,903 | 0.999× [0.946, 1.002] | 8,273 |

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
| Picco RSS | MiB | 10,406 → 10,219 | 0.982× [0.979, 0.989] | 10,953 → 10,859 | 0.993× [0.984, 0.993] | 7,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0311 → 0,0272 | 0.876× [0.860, 1.776] | 0,0347 → 0,0350 | 1.012× [0.423, 1.022] | 0,0186 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 212 → 217 | 1.005× [0.973, 1.028] | 215 → 215 | 1.009× [0.991, 1.034] | 191 |
| CPU di sistema | ms | 13,800 → 14,044 | 1.024× [0.779, 1.038] | 13,644 → 14,241 | 1.044× [0.966, 1.909] | 5,652 |
| CPU totale | ms | 24,831 → 24,953 | 1.021× [0.766, 1.035] | 25,109 → 25,648 | 1.021× [0.977, 1.823] | 6,901 |
| CPU utente | ms | 11,031 → 10,909 | 1.000× [0.749, 1.048] | 11,465 → 11,407 | 0.995× [0.991, 1.730] | 1,274 |
| Occupazione CPU del processo | % | 14,89 → 14,43 | 0.980× [0.821, 1.041] | 14,89 → 15,10 | 0.998× [0.983, 1.726] | 5,42 |
| RSS corrente a fine telemetria | MiB | 10,203 → 10,016 | 0.982× [0.979, 0.989] | 10,750 → 10,656 | 0.993× [0.984, 0.993] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 22,400 → 22,415 | 1.005× [0.960, 1.072] | 22,412 → 21,890 | 0.977× [0.946, 1.006] | 3,440 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 5,186 → 4,684 | 0.896× [0.871, 1.657] | 5,928 → 5,949 | 1.016× [0.447, 1.036] | 2,390 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 82 | 1.051× [0.964, 1.060] | 94 → 100 | 1.075× [0.959, 1.085] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,406 → 10,219 | 0.982× [0.979, 0.989] | 10,953 → 10,859 | 0.993× [0.984, 0.993] | 7,250 |
| Intervallo wall della telemetria | ms | 166,016 → 165,904 | 0.995× [0.933, 1.041] | 165,930 → 169,881 | 1.024× [0.994, 1.057] | 128,305 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 11,416 → 11,715 | 1.007× [1.006, 1.026] | 11,649 → 11,516 | 0.989× [0.922, 1.055] | 3,258 |
| Operazioni completate (totale) | op/s | 1.707,85 → 1.541,77 | 0.903× [0.903, 0.940] | 1.533,14 → 1.524,43 | 0.994× [0.861, 1.011] | 2.065,52 |
| Operazioni completate, checkpoint finale incluso | op/s | 1.604,78 → 1.456,77 | 0.908× [0.907, 0.944] | 1.425,31 → 1.425,58 | 1.000× [0.866, 1.011] | 2.012,14 |
| Scritture completate, checkpoint finale incluso | op/s | 200,60 → 182,10 | 0.908× [0.907, 0.944] | 178,16 → 178,20 | 1.000× [0.866, 1.011] | 251,52 |
| Letture completate | op/s | 1.494,37 → 1.349,05 | 0.903× [0.903, 0.940] | 1.341,50 → 1.333,87 | 0.994× [0.861, 1.011] | 1.807,33 |
| Lettura completata · frequenza di servizio | op/s | 29.626,36 → 28.250,41 | 0.928× [0.844, 1.011] | 21.782,14 → 21.219,15 | 0.965× [0.933, 1.031] | 41.040,08 |
| Preparazione | ms | 29,317 → 28,377 | 0.968× [0.957, 1.007] | 48,779 → 49,286 | 1.000× [0.938, 1.153] | 21,037 |
| Durata totale del carico | ms | 149,896 → 166,043 | 1.108× [1.064, 1.108] | 166,978 → 167,932 | 1.006× [0.989, 1.162] | 123,940 |
| Scritture completate | op/s | 213,48 → 192,72 | 0.903× [0.903, 0.940] | 191,64 → 190,55 | 0.994× [0.861, 1.011] | 258,19 |
| Scrittura completata · frequenza di servizio | op/s | 213,59 → 192,89 | 0.903× [0.903, 0.940] | 191,81 → 190,72 | 0.994× [0.861, 1.011] | 258,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 19,666 → 20,292 | 1.059× [0.983, 1.104] | 29,333 → 29,979 | 1.065× [1.022, 1.100] | 12,646 |
| Lettura completata · P95 | µs | 116,250 → 164,125 | 1.366× [1.303, 1.520] | 203,708 → 196,708 | 1.081× [0.919, 1.097] | 73,500 |
| Lettura completata · P99 | µs | 366,500 → 353,375 | 0.988× [0.811, 1.202] | 446,250 → 491 | 1.189× [0.838, 1.351] | 138,875 |
| Lettura completata · minimo dei campioni | µs | 1,208 → 1,125 | 0.931× [0.788, 1.142] | 1,292 → 1,667 | 1.290× [1.091, 1.428] | 2,542 |
| Lettura completata · massimo dei campioni | µs | 392,208 → 378,875 | 1.052× [0.781, 1.098] | 487,083 → 504,208 | 1.035× [0.596, 1.382] | 247,917 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 3,913 → 4,032 | 1.047× [1.000, 1.319] | 4,087 → 4,116 | 1.011× [1.006, 1.307] | 3,968 |
| Scrittura completata · P95 | ms | 14,990 → 15,069 | 1.005× [0.997, 1.069] | 15,088 → 14,912 | 1.000× [0.931, 1.001] | 4,062 |
| Scrittura completata · minimo dei campioni | ms | 2,933 → 2,973 | 1.014× [0.989, 1.043] | 3,017 → 2,899 | 0.967× [0.945, 0.979] | 2,995 |
| Scrittura completata · massimo dei campioni | ms | 16,064 → 16,099 | 1.001× [0.766, 1.443] | 15,885 → 16,934 | 1.063× [1.062, 1.066] | 7,665 |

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
| Picco RSS | MiB | 10,969 → 10,797 | 0.986× [0.981, 0.990] | 12,078 → 12,078 | 0.997× [0.991, 1.003] | 7,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,841 → 0,841 | 1.000× [1.000, 1.000] | 0,688 → 0,688 | 1.000× [1.000, 1.000] | 3,645 |
| Potenza media attribuita | W | 0,0879 → 0,0486 | 0.579× [0.502, 0.956] | 0,0492 → 0,0466 | 0.893× [0.495, 1.034] | 0,0339 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 337 → 340 | 1.006× [1.006, 1.059] | 328 → 294 | 0.950× [0.880, 0.979] | 341 |
| CPU di sistema | ms | 10,582 → 14,726 | 1.506× [1.022, 1.669] | 16,036 → 16,237 | 1.017× [1.000, 1.620] | 7,414 |
| CPU totale | ms | 19,863 → 27,033 | 1.469× [1.019, 1.569] | 31,053 → 31,492 | 1.027× [1.000, 1.521] | 9,527 |
| CPU utente | ms | 9,281 → 12,307 | 1.426× [1.015, 1.464] | 15,017 → 15,258 | 1.039× [1.001, 1.427] | 2,257 |
| Occupazione CPU del processo | % | 13,25 → 16,10 | 1.326× [0.958, 1.416] | 18,31 → 18,97 | 1.022× [1.011, 1.309] | 7,69 |
| RSS corrente a fine telemetria | MiB | 10,406 → 10,219 | 0.990× [0.982, 0.995] | 11,547 → 11,516 | 0.997× [0.991, 1.003] | 7,609 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 3,719 → 3,719 | 1.000× [1.000, 1.000] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 24,809 → 22,396 | 0.903× [0.903, 0.940] | 22,271 → 22,144 | 0.994× [0.861, 1.011] | 3,561 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 13,180 → 8,170 | 0.642× [0.556, 1.017] | 8,221 → 7,934 | 0.898× [0.575, 1.023] | 4,227 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 119 → 127 | 1.015× [1.000, 1.104] | 177 → 182 | 1.011× [1.000, 1.118] | 19 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,969 → 10,797 | 0.986× [0.981, 0.990] | 12,078 → 12,078 | 0.997× [0.991, 1.003] | 7,750 |
| Intervallo wall della telemetria | ms | 149,896 → 166,043 | 1.108× [1.064, 1.108] | 166,978 → 167,932 | 1.006× [0.989, 1.162] | 123,940 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 10,458 → 10,830 | 1.005× [0.995, 1.038] | 11,419 → 10,498 | 0.919× [0.902, 0.931] | 4,459 |
| Operazioni completate (totale) | op/s | 361,63 → 355,07 | 0.967× [0.897, 1.115] | 357,68 → 361,31 | 1.010× [0.965, 1.016] | 530,21 |
| Operazioni completate, checkpoint finale incluso | op/s | 356,37 → 349,55 | 0.967× [0.899, 1.113] | 352,00 → 355,91 | 1.011× [0.967, 1.017] | 524,64 |
| Scritture completate, checkpoint finale incluso | op/s | 178,19 → 174,78 | 0.967× [0.899, 1.113] | 176,00 → 177,96 | 1.011× [0.967, 1.017] | 262,32 |
| Letture completate | op/s | 180,81 → 177,53 | 0.967× [0.897, 1.115] | 178,84 → 180,66 | 1.010× [0.965, 1.016] | 265,11 |
| Lettura completata · frequenza di servizio | op/s | 98.822,93 → 82.700,80 | 0.837× [0.767, 0.912] | 64.540,56 → 58.533,42 | 0.956× [0.907, 1.004] | 209.519,04 |
| Preparazione | ms | 25,649 → 23,944 | 0.975× [0.919, 0.980] | 34,833 → 33,450 | 1.021× [0.941, 1.110] | 14,998 |
| Durata totale del carico | ms | 707,911 → 720,987 | 1.034× [0.897, 1.114] | 715,725 → 708,527 | 0.990× [0.984, 1.036] | 482,824 |
| Scritture completate | op/s | 180,81 → 177,53 | 0.967× [0.897, 1.115] | 178,84 → 180,66 | 1.010× [0.965, 1.016] | 265,11 |
| Scrittura completata · frequenza di servizio | op/s | 180,84 → 177,57 | 0.967× [0.897, 1.115] | 178,86 → 180,67 | 1.010× [0.966, 1.016] | 265,16 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 12,125 → 14 | 1.155× [1.119, 1.363] | 22 → 21,104 | 0.966× [0.943, 1.010] | 4,292 |
| Lettura completata · P95 | µs | 16,416 → 21,333 | 1.300× [1.252, 1.460] | 26,542 → 31,708 | 1.195× [0.954, 1.219] | 6,916 |
| Lettura completata · P99 | µs | 91 → 82,209 | 1.046× [0.830, 1.124] | 107,083 → 116,750 | 1.091× [0.978, 1.136] | 10,958 |
| Lettura completata · minimo dei campioni | µs | 1,333 → 1,500 | 1.156× [1.125, 1.348] | 1,041 → 1,333 | 1.000× [0.959, 1.280] | 4,083 |
| Lettura completata · massimo dei campioni | µs | 250,958 → 295,541 | 1.178× [0.887, 1.307] | 285,125 → 292,417 | 1.078× [1.022, 1.142] | 29,666 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 4,116 → 4,160 | 1.055× [0.947, 1.056] | 4,134 → 4,086 | 0.997× [0.989, 1.176] | 3,971 |
| Scrittura completata · P95 | ms | 15,032 → 15,062 | 0.999× [0.997, 1.139] | 15,124 → 15,088 | 0.999× [0.942, 1.060] | 4,037 |
| Scrittura completata · P99 | ms | 16,048 → 16,939 | 1.056× [0.995, 1.065] | 16,049 → 16,083 | 0.996× [0.970, 1.002] | 4,870 |
| Scrittura completata · minimo dei campioni | ms | 2,972 → 2,898 | 0.975× [0.946, 1.037] | 2,946 → 2,981 | 1.009× [0.980, 1.012] | 2,948 |
| Scrittura completata · massimo dei campioni | ms | 17,029 → 16,991 | 0.998× [0.968, 1.055] | 17,008 → 16,948 | 1.056× [0.943, 1.120] | 6,784 |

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
| Picco RSS | MiB | 9,062 → 8,922 | 0.986× [0.984, 0.986] | 9,312 → 9,250 | 0.995× [0.992, 0.995] | 6,859 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,235 → 1,235 | 1.000× [1.000, 1.039] | 1,215 → 1,215 | 1.000× [1.000, 1.000] | 89,800 |
| Potenza media attribuita | W | 0,0149 → 0,0200 | 1.341× [0.372, 2.602] | 0,0277 → 0,0176 | 1.106× [0.486, 1.106] | 0,0077 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 843 → 851 | 1.009× [1.001, 1.025] | 853 → 853 | 1.001× [0.983, 1.012] | 560 |
| CPU di sistema | ms | 64,271 → 61,391 | 1.082× [0.707, 1.445] | 66,019 → 66,186 | 1.003× [0.993, 1.203] | 27,045 |
| CPU totale | ms | 113,887 → 107,655 | 1.018× [0.698, 1.444] | 112,018 → 114,111 | 1.019× [0.970, 1.200] | 30,282 |
| CPU utente | ms | 49,616 → 46,264 | 0.931× [0.686, 1.442] | 41,459 → 44,891 | 1.065× [0.926, 1.197] | 3,237 |
| Occupazione CPU del processo | % | 15,89 → 14,93 | 0.984× [0.778, 1.295] | 16,00 → 15,68 | 1.035× [0.980, 1.159] | 6,22 |
| RSS corrente a fine telemetria | MiB | 8,891 → 8,750 | 0.986× [0.984, 0.986] | 9,141 → 9,078 | 0.995× [0.991, 0.995] | 6,812 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 17,594 → 17,594 | 1.000× [1.000, 1.039] | 17,594 → 17,594 | 1.000× [1.000, 1.000] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 24,545 → 24,402 | 1.005× [0.897, 1.115] | 24,582 → 24,831 | 1.010× [0.965, 1.016] | 3,633 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,569 → 14,648 | 1.386× [0.414, 2.333] | 19,192 → 12,497 | 1.089× [0.503, 1.095] | 3,731 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 70 → 66 | 0.956× [0.930, 0.986] | 70 → 70 | 0.986× [0.971, 1.014] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,062 → 8,922 | 0.986× [0.984, 0.986] | 9,312 → 9,250 | 0.995× [0.992, 0.995] | 6,859 |
| Intervallo wall della telemetria | ms | 707,911 → 720,987 | 1.034× [0.897, 1.114] | 715,725 → 708,527 | 0.990× [0.984, 1.036] | 482,824 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 17,598 → 16,596 | 0.942× [0.710, 1.000] | 16,559 → 16,435 | 0.994× [0.853, 1.000] | 8,553 |
| Commit | ms | 17,598 → 16,596 | 0.942× [0.710, 1.000] | 16,559 → 16,435 | 0.994× [0.853, 1.000] | 4,465 |
| Caricamento con tutte le fasi previste | ms | 18,954 → 18,035 | 0.944× [0.728, 1.000] | 30,987 → 30,053 | 0.966× [0.942, 0.970] | 9,061 |
| Righe, tutte le fasi previste | righe/s | 52.760,0 → 55.447,6 | 1.060× [1.000, 1.373] | 32.271,7 → 33.274,3 | 1.035× [1.031, 1.062] | 110.361,0 |
| Consolidamento | ms | — | — | 13,034 → 12,095 | 0.927× [0.925, 1.065] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 396.008,24 → 385.862,02 | 1.042× [0.971, 1.331] | 397.329,94 → 394.788,79 | 1.013× [0.951, 1.102] | 263.740,90 |
| Caricamento durevole | ms | 18,954 → 18,035 | 0.944× [0.728, 1.000] | 17,939 → 17,851 | 0.996× [0.861, 1.001] | 9,061 |
| Righe durevoli | righe/s | 52.760,0 → 55.447,6 | 1.060× [1.000, 1.373] | 55.743,0 → 56.018,1 | 1.004× [0.999, 1.162] | 110.361,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.681,23 → 46.783,63 | 1.094× [0.924, 1.262] | 52.562,42 → 52.980,69 | 1.005× [0.998, 1.008] | 53.932,78 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 326.946,97 → 359.247,02 | 1.099× [1.070, 1.150] | 359.272,83 → 358.217,51 | 0.985× [0.973, 1.236] | 28.783,94 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 221.405,48 → 200.666,21 | 0.874× [0.850, 1.249] | 170.695,07 → 175.180,44 | 1.151× [0.889, 1.322] | 7.564,75 |
| Caricamento SQL | ms | 1,380 → 1,439 | 0.998× [0.959, 1.043] | 1,381 → 1,401 | 1.015× [0.966, 1.031] | 0,508 |
| Righe caricate | righe/s | 724.659,2 → 695.108,2 | 1.002× [0.959, 1.042] | 724.353,7 → 713.584,9 | 0.985× [0.970, 1.035] | 1.969.310,3 |
| Apertura e DDL | ms | 14,126 → 12,538 | 0.903× [0.834, 1.048] | 13,223 → 13,466 | 1.017× [0.906, 1.028] | 10,362 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 454.586,78 → 493.875,94 | 1.092× [0.930, 1.210] | 472.455,83 → 441.189,45 | 0.934× [0.847, 1.216] | 223.045,01 |
| Riapertura | µs | 232,667 → 224,917 | 0.967× [0.920, 1.102] | 213,041 → 224,750 | 1.026× [0.993, 1.056] | 726,209 |
| Transazione con rollback | µs | 39,875 → 38,416 | 0.963× [0.907, 0.976] | 37,125 → 38,125 | 1.024× [1.016, 1.048] | 15,083 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 86.267,88 → 79.681,27 | 0.957× [0.924, 0.996] | 87.720,84 → 95.538,36 | 1.072× [0.947, 1.363] | 33.241,37 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 77,917 → 71,125 | 0.820× [0.791, 0.913] | 69,875 → 67,208 | 0.958× [0.928, 1.330] | 14,375 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 1,083 | 1.000× [0.848, 1.040] | 1,042 → 1,041 | 1.000× [0.999, 1.000] | 3,500 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,958 → 0,917 | 0.954× [0.881, 1.044] | 0,917 → 0,916 | 1.000× [0.999, 1.050] | 3,208 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,291 → 8,333 | 0.947× [0.862, 1.055] | 8,375 → 8,333 | 0.991× [0.871, 1.105] | 4,875 |
| Equi-JOIN · prima chiamata | µs | 73,917 → 76,750 | 1.038× [1.034, 1.350] | 71,750 → 79,041 | 1.142× [0.953, 1.157] | 38,833 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,292 → 18,958 | 0.958× [0.934, 1.213] | 16,459 → 16,625 | 0.987× [0.937, 1.186] | 19,917 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 14 → 14,916 | 1.037× [1.030, 1.065] | 14,125 → 13,417 | 0.907× [0.885, 1.086] | 15,292 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 35,500 → 35,958 | 0.821× [0.567, 1.104] | 30 → 28,458 | 1.000× [0.949, 1.012] | 21 |
| SUM filtrata · prima chiamata | µs | 110,292 → 109,791 | 1.027× [0.995, 1.039] | 134,875 → 132,875 | 0.985× [0.839, 1.071] | 44,541 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,875 → 1,791 | 0.938× [0.911, 0.999] | 1,875 → 1,708 | 0.976× [0.891, 0.978] | 34,416 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 → 1,584 | 1.000× [0.927, 1.026] | 1,583 → 1,625 | 1.027× [1.000, 1.051] | 34 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 8,125 → 6,792 | 0.836× [0.768, 0.944] | 6,917 → 6,667 | 1.039× [0.919, 1.048] | 36,417 |
| GROUP BY COUNT · prima chiamata | µs | 215,208 → 202,208 | 0.940× [0.834, 0.986] | 234,583 → 233,209 | 0.998× [0.955, 1.017] | 153,500 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,667 → 3,708 | 1.211× [0.767, 1.398] | 5,875 → 4 | 1.000× [0.645, 1.143] | 131,250 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,833 → 3,208 | 1.045× [0.929, 1.132] | 3,083 → 2,917 | 0.922× [0.906, 0.946] | 128,709 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 8,750 → 9,292 | 0.905× [0.771, 1.121] | 10,250 → 10,250 | 1.000× [0.514, 1.235] | 137,500 |
| Ricerca puntuale · prima chiamata | µs | 42,708 → 44,625 | 1.097× [1.045, 1.307] | 69,291 → 73,750 | 1.110× [1.005, 1.132] | 8,792 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,458 → 1,333 | 0.938× [0.800, 1.057] | 1,292 → 1,291 | 0.939× [0.936, 1.097] | 4,333 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,250 → 1,084 | 0.928× [0.867, 1.033] | 1,250 → 1,125 | 0.866× [0.843, 1.111] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,917 → 5,125 | 1.042× [0.924, 1.102] | 5,333 → 5,625 | 1.055× [0.767, 1.462] | 5,417 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 59,083 → 58,166 | 0.990× [0.984, 1.282] | 85,958 → 91,750 | 1.026× [1.016, 1.067] | 35,125 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,500 → 11,333 | 1.108× [1.011, 1.218] | 9,250 → 8,542 | 0.923× [0.820, 1.296] | 30,333 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,750 → 8,917 | 1.000× [0.943, 1.070] | 8,416 → 8,042 | 0.956× [0.850, 1.138] | 27,958 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 16,333 → 16,375 | 1.080× [0.987, 1.281] | 19,125 → 16,625 | 0.869× [0.640, 0.900] | 31,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 560 → 560 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS, commit | MiB | 8,078 → 7,953 | 0.986× [0.985, 0.992] | 8,016 → 7,969 | 0.996× [0.994, 0.996] | 6,672 |
| Picco RSS, consolidamento | MiB | — | — | 8,266 → 8,266 | 1.004× [0.998, 1.006] | — |
| Picco RSS, caricamento sql | MiB | 7,484 → 7,484 | 1.000× [0.996, 1.006] | 7,453 → 7,500 | 1.008× [1.002, 1.011] | 6,672 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 560 → 560 | 1.000× [1.000, 1.000] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 573,44 → 573,44 | 1.000× [1.000, 1.000] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,516 | 1.000× [0.995, 1.000] | 6,547 → 6,531 | 0.998× [0.995, 1.000] | 6,547 |
| Picco RSS | MiB | 9 → 8,984 | 0.998× [0.998, 1.002] | 9,219 → 9,172 | 0.995× [0.990, 0.998] | 6,953 |
| Picco RSS, riapertura | MiB | 9 → 8,984 | 1.000× [0.998, 1.002] | 9,219 → 9,172 | 0.995× [0.990, 0.998] | 6,953 |
| Picco RSS, transazione con rollback | MiB | 8,969 → 8,938 | 0.998× [0.995, 1.000] | 9,188 → 9,156 | 0.997× [0.990, 0.998] | 6,922 |
| RSS corrente | MiB | 9 → 8,984 | 0.998× [0.998, 1.002] | 9,219 → 9,172 | 0.995× [0.990, 0.998] | 6,953 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,525 → 1,525 | 1.000× [1.000, 1.000] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,821 → 20,821 | 1.000× [1.000, 1.000] | 35,840 → 35,840 | 1.000× [1.000, 1.000] | 6,144 |
| Potenza media attribuita | W | 0,2854 → 0,3034 | 1.065× [0.997, 1.277] | 0,2465 → 0,2504 | 1.021× [1.016, 1.023] | 0,4748 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 32 → 32 | 1.000× [0.941, 1.065] | 51 → 48 | 0.941× [0.922, 1.064] | 22 |
| CPU totale per riga logica del carico | ns/riga | 5.355 → 5.314 | 0.954× [0.946, 0.992] | 6.952 → 6.972 | 0.991× [0.983, 1.003] | 4.793 |
| CPU di sistema | ms | 3,495 → 3,621 | 0.979× [0.963, 1.036] | 4,621 → 4,604 | 0.987× [0.972, 1.013] | 2,478 |
| CPU totale | ms | 5,355 → 5,314 | 0.954× [0.946, 0.992] | 6,952 → 6,972 | 0.991× [0.983, 1.003] | 4,793 |
| CPU utente | ms | 1,860 → 1,688 | 0.910× [0.877, 0.911] | 2,405 → 2,368 | 0.985× [0.973, 1.029] | 2,338 |
| Occupazione CPU del processo | % | 15,17 → 16,71 | 1.052× [0.937, 1.245] | 15,25 → 15,53 | 1.018× [1.017, 1.041] | 22,07 |
| RSS corrente a fine telemetria | MiB | 9 → 8,984 | 0.998× [0.998, 1.002] | 9,219 → 9,172 | 0.995× [0.990, 0.998] | 6,938 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 488 → 488 | 1.000× [1.000, 1.000] | 840 → 840 | 1.000× [1.000, 1.000] | 144 |
| Velocità di scrittura attribuita | MiB/s | 13,531 → 14,986 | 1.112× [0.983, 1.255] | 17,998 → 18,268 | 1.035× [1.015, 1.051] | 6,415 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,785 → 9,648 | 1.014× [0.957, 1.018] | 11,233 → 11,199 | 0.986× [0.974, 1.001] | 10,408 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.785,17 → 9.647,66 | 1.014× [0.957, 1.018] | 11.232,88 → 11.198,70 | 0.986× [0.974, 1.001] | 10.407,63 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 233 → 232 | 0.996× [0.996, 1.004] | 247 → 244 | 0.988× [0.976, 0.996] | 107 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 9 → 8,984 | 0.998× [0.998, 1.002] | 9,219 → 9,172 | 0.995× [0.990, 0.998] | 6,953 |
| Intervallo wall della telemetria | ms | 35,220 → 31,801 | 0.899× [0.797, 1.018] | 45,579 → 44,905 | 0.966× [0.952, 0.985] | 21,921 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 20,362 → 19,383 | 0.908× [0.857, 0.957] | 20,362 → 18,626 | 0.913× [0.893, 0.996] | 8,312 |
| Commit | ms | 20,362 → 19,383 | 0.908× [0.857, 0.957] | 20,362 → 18,626 | 0.913× [0.893, 0.996] | 3,415 |
| Caricamento con tutte le fasi previste | ms | 23,938 → 22,871 | 0.919× [0.876, 0.963] | 40,961 → 40,033 | 0.998× [0.929, 1.000] | 13,035 |
| Righe, tutte le fasi previste | righe/s | 417.753,8 → 437.235,7 | 1.088× [1.039, 1.142] | 244.134,2 → 249.796,5 | 1.002× [1.000, 1.076] | 767.143,3 |
| Consolidamento | ms | — | — | 17,871 → 17,905 | 0.997× [0.953, 1.112] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 424.052,24 → 415.247,90 | 1.004× [0.855, 1.242] | 408.163,27 → 413.770,27 | 1.014× [0.926, 1.085] | 214.297,96 |
| Caricamento durevole | ms | 23,938 → 22,871 | 0.919× [0.876, 0.963] | 23,833 → 22,128 | 0.924× [0.911, 0.999] | 13,035 |
| Righe durevoli | righe/s | 417.753,8 → 437.235,7 | 1.088× [1.039, 1.142] | 419.584,1 → 451.926,3 | 1.082× [1.001, 1.098] | 767.143,3 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.681,23 → 52.061,10 | 1.046× [0.995, 1.206] | 49.979,01 → 53.096,59 | 1.059× [1.017, 1.062] | 50.589,88 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 356.049,28 → 354.007,36 | 0.994× [0.711, 1.213] | 349.846,07 → 302.279,19 | 0.844× [0.631, 1.008] | 3.315,01 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 232.104,73 → 212.756,90 | 0.917× [0.911, 0.950] | 179.359,33 → 199.656,59 | 0.976× [0.961, 1.198] | 783,74 |
| Caricamento SQL | ms | 3,575 → 3,507 | 0.982× [0.981, 0.996] | 3,471 → 3,502 | 1.012× [0.990, 1.017] | 4,723 |
| Righe caricate | righe/s | 2.796.974,3 → 2.851.541,6 | 1.018× [1.004, 1.020] | 2.880.979,3 → 2.855.511,1 | 0.988× [0.983, 1.010] | 2.117.149,1 |
| Apertura e DDL | ms | 12,355 → 12,944 | 1.025× [0.964, 1.141] | 13,110 → 13,314 | 0.996× [0.952, 1.058] | 8,508 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 497.958,37 → 436.376,33 | 0.851× [0.846, 1.234] | 396.070,98 → 410.947,65 | 1.053× [0.929, 1.267] | 222.627,90 |
| Riapertura | µs | 220,292 → 222,916 | 1.015× [0.931, 1.033] | 220,625 → 230,708 | 1.011× [0.999, 1.090] | 740,375 |
| Transazione con rollback | µs | 40,417 → 38,750 | 0.959× [0.921, 1.100] | 38,417 → 39,542 | 1.029× [0.969, 1.112] | 32,667 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 88.432,97 → 102.650,43 | 1.084× [0.956, 1.274] | 83.858,85 → 92.805,70 | 1.033× [0.992, 1.179] | 32.397,27 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 68,917 → 67,083 | 0.985× [0.920, 1.126] | 68,584 → 70,416 | 1.027× [0.915, 1.181] | 15 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1 → 1,125 | 1.125× [0.920, 1.317] | 1,042 → 1 | 1.000× [0.923, 1.040] | 4,291 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 1,041 | 1.136× [0.905, 1.190] | 0,875 → 0,917 | 1.100× [0.954, 1.143] | 4 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 7,792 → 7,625 | 1.017× [0.710, 1.139] | 8,125 → 7,792 | 0.959× [0.925, 1.080] | 6,125 |
| Equi-JOIN · prima chiamata | µs | 75,250 → 74,041 | 1.016× [0.971, 1.171] | 76,250 → 78,333 | 1.041× [1.027, 1.077] | 37,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,375 → 17 | 0.951× [0.841, 0.964] | 17,584 → 18,166 | 0.986× [0.967, 1.092] | 17,750 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,708 → 12,875 | 0.945× [0.861, 0.960] | 13,708 → 12,750 | 0.933× [0.916, 0.981] | 15,333 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 32,542 → 30 | 0.951× [0.864, 0.966] | 32,041 → 31,334 | 0.945× [0.846, 0.978] | 30,458 |
| SUM filtrata · prima chiamata | µs | 689,542 → 706,500 | 1.023× [1.015, 1.048] | 832,750 → 854,625 | 1.018× [1.007, 1.064] | 313,542 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,875 | 1.023× [0.953, 1.276] | 1,708 → 2 | 1.231× [0.999, 2.049] | 301,208 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,541 → 1,708 | 1.025× [0.973, 1.223] | 1,583 → 1,750 | 1.105× [1.001, 1.128] | 300,875 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,833 → 6,709 | 0.988× [0.719, 1.378] | 7,209 → 8,333 | 1.170× [0.979, 1.428] | 303,708 |
| GROUP BY COUNT · prima chiamata | ms | 1,662 → 1,632 | 0.976× [0.972, 0.983] | 1,813 → 1,735 | 0.946× [0.932, 1.002] | 1,371 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,004 | 1.151× [1.067, 1.257] | 0,004 → 0,003 | 0.828× [0.807, 0.960] | 1,275 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.060× [1.000, 1.064] | 0,003 → 0,003 | 0.929× [0.915, 0.986] | 1,271 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,009 → 0,009 | 0.934× [0.831, 1.040] | 0,009 → 0,010 | 1.113× [0.690, 1.429] | 1,286 |
| Ricerca puntuale · prima chiamata | µs | 43,833 → 44,708 | 1.067× [0.960, 1.217] | 71,167 → 76,834 | 1.116× [0.785, 1.132] | 8,916 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,375 → 1,291 | 0.968× [0.885, 0.969] | 1,375 → 1,250 | 1.000× [0.833, 1.182] | 4,375 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,208 → 1,084 | 0.964× [0.807, 0.965] | 1,166 → 1,166 | 1.001× [1.000, 1.039] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,500 → 6,416 | 1.376× [1.079, 1.426] | 6,750 → 5,209 | 0.898× [0.744, 1.049] | 5,417 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 58,500 → 55,500 | 0.988× [0.949, 0.988] | 90,459 → 86,083 | 0.975× [0.925, 1.006] | 37,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,959 → 8,458 | 0.835× [0.828, 1.307] | 10,166 → 10 | 0.984× [0.830, 1.250] | 30,375 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,750 → 7,875 | 0.886× [0.822, 1.020] | 8,750 → 8,583 | 0.981× [0.938, 1.064] | 26,541 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,625 → 16,125 | 0.878× [0.849, 1.093] | 18,500 → 15,042 | 0.813× [0.720, 0.888] | 36,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,969 → 1,969 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS, commit | MiB | 9,297 → 9,188 | 0.988× [0.983, 1.000] | 9,297 → 9,219 | 0.992× [0.988, 0.995] | 6,797 |
| Picco RSS, consolidamento | MiB | — | — | 9,547 → 9,500 | 0.995× [0.993, 1.003] | — |
| Picco RSS, caricamento sql | MiB | 7,516 → 7,562 | 1.010× [1.000, 1.015] | 7,531 → 7,594 | 1.008× [1.006, 1.008] | 6,797 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,969 → 1,969 | 1.000× [1.000, 1.000] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 206,44 → 206,44 | 1.000× [1.000, 1.000] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,531 → 6,516 | 0.998× [0.995, 1.000] | 6,531 → 6,531 | 1.000× [0.998, 1.000] | 6,562 |
| Picco RSS | MiB | 10,344 → 10,219 | 0.988× [0.986, 0.991] | 10,516 → 10,422 | 0.996× [0.990, 0.997] | 7,391 |
| Picco RSS, riapertura | MiB | 10,344 → 10,203 | 0.988× [0.986, 0.989] | 10,516 → 10,422 | 0.996× [0.990, 0.997] | 7,312 |
| Picco RSS, transazione con rollback | MiB | 10,312 → 10,172 | 0.986× [0.982, 0.989] | 10,484 → 10,406 | 0.996× [0.990, 0.999] | 7,297 |
| RSS corrente | MiB | 10,344 → 10,219 | 0.988× [0.986, 0.991] | 10,516 → 10,422 | 0.996× [0.990, 0.997] | 7,391 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,448 → 2,448 | 1.000× [1.000, 1.000] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,530 → 10,530 | 1.000× [1.000, 1.000] | 21,367 → 21,367 | 1.000× [1.000, 1.000] | 1,502 |
| Potenza media attribuita | W | 0,4020 → 0,3627 | 0.925× [0.902, 0.932] | 0,4016 → 0,3770 | 0.939× [0.939, 0.945] | 0,8763 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 33 → 34 | 1.030× [0.912, 1.062] | 52 → 50 | 1.000× [0.943, 1.000] | 23 |
| CPU totale per riga logica del carico | ns/riga | 1.233,90 → 1.112,20 | 0.901× [0.898, 0.921] | 1.830,20 → 1.732,20 | 0.952× [0.923, 0.960] | 1.817,60 |
| CPU di sistema | ms | 5,143 → 4,987 | 0.970× [0.953, 1.012] | 7,425 → 7,303 | 1.000× [0.984, 1.012] | 3,088 |
| CPU totale | ms | 12,339 → 11,122 | 0.901× [0.898, 0.921] | 18,302 → 17,322 | 0.952× [0.923, 0.960] | 18,176 |
| CPU utente | ms | 7,196 → 6,135 | 0.858× [0.853, 0.860] | 10,852 → 9,880 | 0.910× [0.873, 0.943] | 15,083 |
| Occupazione CPU del processo | % | 29,93 → 28,00 | 0.936× [0.934, 0.959] | 31,69 → 30,24 | 0.962× [0.954, 0.970] | 55,70 |
| RSS corrente a fine telemetria | MiB | 10,344 → 10,219 | 0.988× [0.986, 0.991] | 10,516 → 10,422 | 0.996× [0.990, 0.997] | 7,375 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,410 → 2,410 | 1.000× [1.000, 1.000] | 4,891 → 4,891 | 1.000× [1.000, 1.000] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 61,004 → 61,950 | 1.039× [1.016, 1.064] | 84,682 → 84,908 | 1.010× [1.003, 1.043] | 10,492 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,903 → 14,110 | 0.888× [0.875, 0.889] | 23,194 → 21,354 | 0.929× [0.907, 0.936] | 28,864 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.590,31 → 1.411,03 | 0.888× [0.875, 0.889] | 2.319,41 → 2.135,39 | 0.929× [0.907, 0.936] | 2.886,38 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 319 → 311 | 0.975× [0.972, 0.981] | 330 → 324 | 0.991× [0.979, 0.994] | 135 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 10,344 → 10,219 | 0.988× [0.986, 0.991] | 10,516 → 10,422 | 0.996× [0.990, 0.997] | 7,391 |
| Intervallo wall della telemetria | ms | 39,508 → 38,905 | 0.962× [0.940, 0.985] | 57,753 → 57,599 | 0.990× [0.959, 0.997] | 32,762 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 26,656 → 24,460 | 0.903× [0.747, 1.010] | 26,644 → 24,443 | 0.912× [0.841, 0.917] | 12,784 |
| Commit | ms | 26,656 → 24,460 | 0.903× [0.747, 1.010] | 26,644 → 24,443 | 0.912× [0.841, 0.917] | 6,739 |
| Caricamento con tutte le fasi previste | ms | 58,775 → 54,823 | 0.932× [0.892, 0.999] | 80,936 → 79,725 | 0.977× [0.965, 0.987] | 42,987 |
| Righe, tutte le fasi previste | righe/s | 170.140,2 → 182.404,1 | 1.073× [1.001, 1.121] | 123.554,5 → 125.430,5 | 1.023× [1.013, 1.037] | 232.629,8 |
| Consolidamento | ms | — | — | 23,184 → 24,048 | 1.061× [0.960, 1.081] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 558.284,95 → 508.543,53 | 0.920× [0.907, 0.981] | 558.098,00 → 555.555,56 | 1.024× [0.943, 1.134] | 76.725,95 |
| Caricamento durevole | ms | 58,775 → 54,823 | 0.932× [0.892, 0.999] | 57,576 → 54,819 | 0.949× [0.945, 0.967] | 42,987 |
| Righe durevoli | righe/s | 170.140,2 → 182.404,1 | 1.073× [1.001, 1.121] | 173.683,0 → 182.417,9 | 1.053× [1.034, 1.058] | 232.629,8 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 55.325,65 → 54.694,42 | 1.045× [0.953, 1.101] | 55.325,03 → 58.593,98 | 1.053× [1.005, 1.124] | 56.205,67 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 340.901,34 → 344.827,59 | 0.986× [0.954, 1.014] | 341.880,34 → 359.247,02 | 1.046× [0.985, 1.051] | 3.163,97 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 243.890,54 → 234.829,98 | 0.963× [0.938, 1.021] | 244.415,11 → 254.232,98 | 1.034× [0.840, 1.054] | 764,33 |
| Caricamento SQL | ms | 31,728 → 30,921 | 0.991× [0.957, 1.019] | 30,647 → 31,130 | 1.016× [0.976, 1.034] | 29,924 |
| Righe caricate | righe/s | 315.174,9 → 323.400,0 | 1.009× [0.981, 1.045] | 326.292,2 → 321.234,4 | 0.984× [0.967, 1.024] | 334.180,4 |
| Apertura e DDL | ms | 13,080 → 13,206 | 1.004× [0.920, 1.114] | 13,498 → 13,748 | 0.989× [0.983, 1.055] | 9,144 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 301.513,60 → 277.793,21 | 0.938× [0.843, 1.063] | 311.681,84 → 297.035,58 | 0.962× [0.364, 0.998] | 44.345,90 |
| Riapertura | µs | 236,333 → 244,625 | 1.031× [1.004, 1.060] | 259,625 → 240,125 | 0.925× [0.860, 1.064] | 799,292 |
| Transazione con rollback | µs | 48,042 → 48,833 | 0.995× [0.973, 1.109] | 46,125 → 46,792 | 1.007× [0.837, 1.035] | 19,125 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.978,60 → 28.462,78 | 1.021× [1.016, 1.035] | 28.429,28 → 27.229,56 | 0.958× [0.939, 1.028] | 7.092,62 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 78,541 → 76,250 | 0.932× [0.916, 1.018] | 82,167 → 72,917 | 0.885× [0.830, 1.052] | 26,667 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,041 → 1,125 | 1.119× [1.001, 1.174] | 1,042 → 1,084 | 1.040× [1.036, 1.088] | 12,875 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,917 → 1,083 | 1.083× [0.999, 1.300] | 0,875 → 0,958 | 1.088× [1.048, 1.210] | 12,125 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,750 → 5,125 | 1.118× [0.916, 1.184] | 4,917 → 4,333 | 0.904× [0.770, 1.034] | 14,292 |
| Equi-JOIN · prima chiamata | µs | 75,875 → 77,250 | 1.089× [0.801, 1.096] | 72,750 → 82,459 | 1.106× [1.074, 1.175] | 39,334 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16 → 14 | 0.907× [0.875, 0.985] | 15,708 → 14,958 | 0.873× [0.870, 1.080] | 16,167 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,500 → 12,625 | 0.956× [0.935, 0.973] | 13,334 → 12,625 | 0.947× [0.931, 1.000] | 14,667 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,958 → 30,667 | 1.078× [0.835, 1.120] | 29,667 → 27,125 | 0.912× [0.848, 0.975] | 21,458 |
| SUM filtrata · prima chiamata | µs | 788,875 → 782,166 | 0.992× [0.928, 1.002] | 791,666 → 820,791 | 1.024× [1.022, 1.037] | 331,875 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,792 → 1,875 | 1.045× [1.000, 1.046] | 1,791 → 1,959 | 1.117× [0.977, 1.175] | 315,833 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,542 → 1,584 | 1.056× [0.950, 1.081] | 1,584 → 1,584 | 1.028× [1.000, 1.075] | 315,084 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,583 → 7,375 | 0.963× [0.940, 1.093] | 7,500 → 6,667 | 0.922× [0.847, 0.969] | 316,875 |
| GROUP BY COUNT · prima chiamata | ms | 1,745 → 1,705 | 0.979× [0.938, 0.980] | 1,740 → 1,741 | 0.992× [0.988, 1.011] | 1,355 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.014× [0.986, 1.114] | 0,003 → 0,003 | 1.000× [0.986, 1.097] | 1,310 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.043× [0.985, 1.044] | 0,003 → 0,003 | 1.032× [1.015, 1.087] | 1,297 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,009 | 1.056× [1.015, 1.085] | 0,008 → 0,008 | 0.929× [0.916, 1.141] | 1,322 |
| Ricerca puntuale · prima chiamata | µs | 47,375 → 47,500 | 0.945× [0.842, 1.065] | 108,292 → 107 | 0.993× [0.964, 1.021] | 34,917 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,167 → 2,209 | 1.040× [1.019, 1.218] | 2,375 → 2,333 | 1.037× [0.965, 1.298] | 22,458 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,959 → 2,125 | 1.064× [1.000, 1.085] | 2 → 2,125 | 1.042× [1.000, 1.105] | 18,708 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,375 → 8,458 | 1.087× [0.819, 1.187] | 6,833 → 7,792 | 1.100× [0.984, 4.598] | 25,542 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 119 → 110,291 | 0.888× [0.845, 0.927] | 203,750 → 216,542 | 1.033× [1.005, 1.064] | 173,167 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,708 → 33,334 | 0.939× [0.911, 1.013] | 32,583 → 34,167 | 1.051× [1.031, 1.074] | 139,416 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,459 → 31,833 | 0.999× [0.997, 1.028] | 32,167 → 32,083 | 0.997× [0.976, 1.018] | 134,708 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 46,208 → 47,250 | 0.919× [0.918, 1.089] | 45,208 → 48,333 | 1.056× [0.898, 1.108] | 146,417 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,562 → 11,516 | 0.993× [0.992, 1.004] | 11,547 → 11,562 | 1.001× [0.997, 1.007] | 8,016 |
| Picco RSS, consolidamento | MiB | — | — | 13 → 13,109 | 1.008× [1.008, 1.012] | — |
| Picco RSS, caricamento sql | MiB | 8,188 → 8,188 | 0.998× [0.996, 1.013] | 8,188 → 8,250 | 1.006× [1.002, 1.015] | 8,016 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,562 | 1.000× [0.998, 1.002] | 6,562 → 6,562 | 1.002× [1.000, 1.002] | 6,562 |
| Picco RSS | MiB | 12,625 → 12,609 | 0.999× [0.990, 1.010] | 14,219 → 14,250 | 1.003× [1.000, 1.004] | 8,781 |
| Picco RSS, riapertura | MiB | 12,609 → 12,609 | 0.999× [0.990, 1.011] | 14,219 → 14,250 | 1.003× [1.000, 1.004] | 8,688 |
| Picco RSS, transazione con rollback | MiB | 12,578 → 12,562 | 0.998× [0.989, 1.011] | 14,172 → 14,219 | 1.003× [1.001, 1.006] | 8,672 |
| RSS corrente | MiB | 12,625 → 12,609 | 0.999× [0.990, 1.010] | 14,219 → 14,250 | 1.003× [1.000, 1.004] | 8,781 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7532 → 0,7597 | 1.009× [0.946, 1.069] | 0,7128 → 0,7148 | 0.989× [0.981, 1.003] | 1,0587 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 42 → 43 | 1.024× [0.953, 1.359] | 61 → 63 | 1.016× [1.016, 1.033] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.268,60 → 4.013 | 0.953× [0.933, 0.969] | 5.332,10 → 5.148,20 | 0.973× [0.961, 0.984] | 4.805,70 |
| CPU di sistema | ms | 8,189 → 7,809 | 0.953× [0.925, 0.976] | 13,072 → 12,464 | 0.952× [0.870, 0.981] | 6,545 |
| CPU totale | ms | 42,686 → 40,130 | 0.953× [0.933, 0.969] | 53,321 → 51,482 | 0.973× [0.961, 0.984] | 48,057 |
| CPU utente | ms | 34,682 → 32,558 | 0.952× [0.923, 0.980] | 40,249 → 39,626 | 0.985× [0.964, 1.005] | 41,593 |
| Occupazione CPU del processo | % | 56,41 → 55,56 | 0.985× [0.936, 1.076] | 54,09 → 53,96 | 0.985× [0.973, 1.015] | 75,02 |
| RSS corrente a fine telemetria | MiB | 12,625 → 12,609 | 0.999× [0.990, 1.010] | 14,219 → 14,250 | 1.003× [1.000, 1.004] | 8,766 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 75,362 → 79,592 | 1.056× [0.983, 1.110] | 110,976 → 114,371 | 1.012× [1.012, 1.032] | 29,575 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,092 → 54,945 | 0.962× [0.955, 0.963] | 70,671 → 68,697 | 0.972× [0.969, 0.977] | 67,818 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.709,24 → 5.494,49 | 0.962× [0.955, 0.963] | 7.067,14 → 6.869,75 | 0.972× [0.969, 0.977] | 6.781,80 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 465 → 464 | 0.998× [0.983, 1.017] | 567 → 569 | 1.005× [1.000, 1.007] | 224 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 12,625 → 12,609 | 0.999× [0.990, 1.010] | 14,219 → 14,250 | 1.003× [1.000, 1.004] | 8,781 |
| Intervallo wall della telemetria | ms | 75,676 → 71,655 | 0.947× [0.901, 1.017] | 99,050 → 96,110 | 0.988× [0.969, 0.988] | 64,057 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 83,787 → 64,439 | 0.769× [0.763, 0.777] | 83,169 → 57,216 | 0.684× [0.670, 0.720] | 30,958 |
| Commit | ms | 83,787 → 64,439 | 0.769× [0.763, 0.777] | 83,169 → 57,216 | 0.684× [0.670, 0.720] | 8,905 |
| Caricamento con tutte le fasi previste | ms | 373,927 → 368,543 | 0.974× [0.950, 0.986] | 513,942 → 464,150 | 0.913× [0.903, 0.956] | 352,506 |
| Righe, tutte le fasi previste | righe/s | 267.431,7 → 271.338,7 | 1.027× [1.015, 1.053] | 194.574,7 → 215.447,4 | 1.095× [1.047, 1.107] | 283.683,5 |
| Consolidamento | ms | — | — | 131,144 → 123,201 | 0.955× [0.918, 1.001] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 500.000 → 528.597,10 | 1.057× [0.885, 1.062] | 504.133,90 → 504.083,07 | 0.972× [0.958, 1.085] | 517,30 |
| Caricamento durevole | ms | 373,927 → 368,543 | 0.974× [0.950, 0.986] | 384,092 → 340,950 | 0.912× [0.886, 0.940] | 352,506 |
| Righe durevoli | righe/s | 267.431,7 → 271.338,7 | 1.027× [1.015, 1.053] | 260.354,1 → 293.298,4 | 1.097× [1.064, 1.129] | 283.683,5 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.669,90 → 53.738,02 | 1.000× [0.983, 1.008] | 56.925,56 → 53.956,64 | 0.948× [0.911, 1.096] | 53.405,11 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 232.115,50 → 211.631,25 | 0.949× [0.869, 1.010] | 240.488,67 → 250.000 | 1.000× [0.937, 1.109] | 191,33 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 192.923,56 → 224.305,77 | 1.048× [0.986, 1.383] | 223.863,89 → 232.558,14 | 1.039× [0.976, 1.053] | 51,22 |
| Caricamento SQL | ms | 289,937 → 304,425 | 1.031× [1.000, 1.050] | 300,973 → 285,231 | 0.981× [0.942, 1.001] | 322,253 |
| Righe caricate | righe/s | 344.902,8 → 328.487,7 | 0.970× [0.952, 1.000] | 332.255,5 → 350.592,7 | 1.019× [0.999, 1.062] | 310.315,6 |
| Apertura e DDL | ms | 14,484 → 14,504 | 1.028× [0.913, 1.118] | 14,298 → 14,194 | 0.993× [0.964, 1.162] | 10,723 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 330.556,66 → 267.866,71 | 0.788× [0.609, 0.836] | 314.960,63 → 246.414,67 | 0.799× [0.700, 0.995] | 47.188,51 |
| Riapertura | µs | 271,875 → 288,042 | 1.047× [1.044, 1.059] | 282,666 → 281,959 | 1.013× [0.837, 1.021] | 845,583 |
| Transazione con rollback | µs | 64,292 → 62,625 | 1.044× [0.938, 1.056] | 61,500 → 64,292 | 0.989× [0.924, 1.045] | 24,875 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 28.537,35 → 26.356,16 | 0.937× [0.924, 0.997] | 26.087,18 → 27.322,26 | 1.026× [0.986, 1.080] | 7.269,64 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,112 → 0,114 | 1.022× [0.989, 1.158] | 0,115 → 0,111 | 0.968× [0.810, 0.971] | 2,445 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.039× [1.039, 1.042] | 0,001 → 0,001 | 0.999× [0.960, 1.081] | 1,926 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000916 → 0,000958 | 1.091× [1.001, 1.095] | 0,000834 → 0,001 | 1.199× [0.920, 1.249] | 1,900 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 → 0,005 | 0.884× [0.883, 1.190] | 0,006 → 0,006 | 1.000× [0.786, 1.153] | 1,980 |
| Equi-JOIN · prima chiamata | µs | 80,209 → 83,208 | 1.067× [1.037, 1.171] | 79,667 → 81,750 | 1.032× [1.026, 1.041] | 41,083 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 14,625 → 15,584 | 1.027× [0.994, 1.154] | 15,291 → 18,208 | 1.215× [0.856, 1.274] | 16,916 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,959 → 13,209 | 1.033× [0.971, 1.044] | 13,250 → 12,667 | 0.956× [0.935, 1.000] | 15,875 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 34,166 → 30,375 | 0.865× [0.857, 0.967] | 30,333 → 30,666 | 1.012× [0.982, 1.112] | 22,791 |
| SUM filtrata · prima chiamata | ms | 8,510 → 8,346 | 0.981× [0.961, 0.994] | 8,373 → 8,379 | 1.010× [0.978, 1.022] | 5,244 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.095× [1.000, 1.114] | 0,002 → 0,002 | 1.071× [0.977, 1.106] | 5,223 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.972× [0.903, 0.974] | 0,002 → 0,002 | 0.953× [0.948, 1.053] | 5,220 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,014 → 0,014 | 1.015× [0.868, 1.024] | 0,014 → 0,013 | 0.918× [0.843, 1.000] | 5,236 |
| GROUP BY COUNT · prima chiamata | ms | 9,972 → 9,805 | 0.982× [0.982, 0.985] | 8,997 → 8,974 | 0.997× [0.983, 1.024] | 20,262 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.028× [0.932, 1.043] | 0,003 → 0,003 | 0.987× [0.934, 1.041] | 19,495 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.000× [0.970, 1.016] | 0,003 → 0,003 | 1.030× [0.913, 1.030] | 19,394 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,014 → 0,010 | 0.913× [0.557, 1.012] | 0,009 → 0,010 | 1.022× [0.896, 1.077] | 19,685 |
| Ricerca puntuale · prima chiamata | µs | 54,250 → 58,166 | 1.096× [1.069, 1.111] | 116,708 → 120,625 | 1.034× [1.013, 1.077] | 49,041 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,208 → 2,666 | 1.255× [1.038, 1.291] | 2,250 → 2,333 | 1.037× [0.931, 1.226] | 21,542 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 → 2,208 | 1.104× [1.041, 1.188] | 2 → 2,166 | 1.062× [0.981, 1.083] | 18,583 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,042 → 8,959 | 1.483× [1.126, 1.509] | 6,667 → 9,500 | 1.471× [0.952, 1.644] | 23,125 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 112,416 → 125,833 | 1.119× [1.075, 1.174] | 216,500 → 212,416 | 0.969× [0.947, 1.007] | 165 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 34 → 36,042 | 0.999× [0.993, 1.102] | 34,833 → 36,250 | 0.963× [0.957, 1.099] | 134,459 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,916 → 31,958 | 1.003× [0.990, 1.009] | 32 → 32 | 0.996× [0.986, 1.009] | 132,792 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 43,208 → 46,542 | 1.077× [1.019, 1.133] | 58,375 → 48,125 | 0.827× [0.812, 1.030] | 144,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 13,984 → 13,891 | 0.994× [0.993, 0.994] | 13,984 → 13,922 | 0.994× [0.992, 1.006] | 9,391 |
| Picco RSS, consolidamento | MiB | — | — | 14,672 → 14,781 | 1.003× [1.002, 1.011] | — |
| Picco RSS, caricamento sql | MiB | 8,219 → 8,172 | 0.994× [0.994, 0.996] | 8,203 → 8,188 | 0.994× [0.994, 1.012] | 9,391 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,578 → 6,547 | 0.998× [0.995, 0.998] | 6,562 → 6,562 | 1.000× [0.998, 1.005] | 6,562 |
| Picco RSS | MiB | 15,016 → 15,047 | 1.002× [0.997, 1.003] | 16 → 15,922 | 0.995× [0.992, 0.999] | 11,656 |
| Picco RSS, riapertura | MiB | 15,016 → 15,047 | 1.002× [0.997, 1.003] | 16 → 15,922 | 0.995× [0.992, 0.999] | 11,656 |
| Picco RSS, transazione con rollback | MiB | 14,969 → 15,016 | 1.003× [0.997, 1.004] | 15,969 → 15,906 | 0.996× [0.992, 1.001] | 11,656 |
| RSS corrente | MiB | 15,016 → 15,047 | 1.002× [0.997, 1.003] | 16 → 15,922 | 0.995× [0.992, 0.999] | 11,656 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2450 → 1,2059 | 0.987× [0.969, 0.997] | 1,1699 → 1,2231 | 1.043× [1.006, 1.045] | 1,2831 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 56 → 56 | 1.036× [1.000, 1.037] | 125 → 127 | 1.008× [1.000, 1.024] | 33 |
| CPU totale per riga logica del carico | ns/riga | 3.711,68 → 3.668,64 | 0.974× [0.947, 0.988] | 4.945,30 → 4.448,33 | 0.916× [0.900, 0.945] | 5.105,20 |
| CPU di sistema | ms | 60,230 → 53,381 | 0.910× [0.849, 0.912] | 107,537 → 83,919 | 0.780× [0.735, 0.841] | 80,333 |
| CPU totale | ms | 371,168 → 366,864 | 0.974× [0.947, 0.988] | 494,530 → 444,833 | 0.916× [0.900, 0.945] | 510,520 |
| CPU utente | ms | 311,473 → 311,911 | 0.999× [0.954, 1.003] | 386,993 → 364,164 | 0.968× [0.933, 0.974] | 429,711 |
| Occupazione CPU del processo | % | 90,84 → 90,68 | 0.998× [0.990, 1.007] | 89,94 → 88,74 | 0.986× [0.985, 0.998] | 96,47 |
| RSS corrente a fine telemetria | MiB | 15,016 → 15,047 | 1.002× [0.997, 1.003] | 16 → 15,922 | 0.995× [0.992, 0.999] | 11,641 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 160,861 → 163,856 | 1.025× [1.019, 1.046] | 233,296 → 255,451 | 1.090× [1.043, 1.095] | 38,259 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 512,411 → 488,822 | 0.954× [0.951, 0.963] | 641,765 → 614,145 | 0.957× [0.955, 0.964] | 679,219 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.124,11 → 4.888,22 | 0.954× [0.951, 0.963] | 6.417,65 → 6.141,45 | 0.957× [0.955, 0.964] | 6.792,19 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 618 → 620 | 1.003× [0.995, 1.005] | 681 → 676 | 0.993× [0.988, 0.999] | 408 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 15,016 → 15,047 | 1.002× [0.997, 1.003] | 16 → 15,922 | 0.995× [0.992, 0.999] | 11,656 |
| Intervallo wall della telemetria | ms | 412,066 → 404,533 | 0.976× [0.956, 0.982] | 548,860 → 501,259 | 0.918× [0.913, 0.959] | 529,187 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 559,596 → 359,284 | 0.642× [0.641, 0.647] | 556,669 → 349,111 | 0.625× [0.601, 0.660] | 116,066 |
| Commit | ms | 559,596 → 359,284 | 0.642× [0.641, 0.647] | 556,669 → 349,111 | 0.625× [0.601, 0.660] | 8,998 |
| Caricamento con tutte le fasi previste | s | 3,403 → 3,313 | 0.961× [0.943, 0.987] | 4,568 → 4,310 | 0.955× [0.939, 0.959] | 3,317 |
| Righe, tutte le fasi previste | righe/s | 293.827,0 → 301.880,8 | 1.041× [1.014, 1.061] | 218.934,1 → 232.004,6 | 1.047× [1.043, 1.065] | 301.451,4 |
| Consolidamento | s | — | — | 1,110 → 1,108 | 0.993× [0.989, 1.032] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 521.811,73 → 538.097,29 | 0.995× [0.979, 1.087] | 560.789,59 → 550.478,92 | 0.954× [0.910, 1.014] | 42,56 |
| Caricamento durevole | s | 3,403 → 3,313 | 0.961× [0.943, 0.987] | 3,457 → 3,202 | 0.935× [0.921, 0.945] | 3,317 |
| Righe durevoli | righe/s | 293.827,0 → 301.880,8 | 1.041× [1.014, 1.061] | 289.249,1 → 312.266,9 | 1.069× [1.059, 1.086] | 301.451,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 52.724,82 → 54.894,38 | 1.041× [0.950, 1.120] | 53.239,63 → 61.068,70 | 1.070× [0.975, 1.208] | 54.720,16 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 130.147,33 → 130.578,99 | 1.010× [0.980, 1.010] | 111.731,84 → 133.038,87 | 1.191× [1.003, 1.528] | 16,82 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 101.352,04 → 124.868,89 | 1.256× [0.608, 1.276] | 99.834,28 → 115.385,50 | 1.160× [1.035, 1.239] | 4,76 |
| Caricamento SQL | s | 2,836 → 2,953 | 1.023× [0.999, 1.055] | 2,899 → 2,835 | 0.999× [0.971, 1.006] | 3,202 |
| Righe caricate | righe/s | 352.655,0 → 338.606,4 | 0.978× [0.948, 1.001] | 344.964,0 → 352.735,9 | 1.001× [0.994, 1.030] | 312.337,8 |
| Apertura e DDL | ms | 15,220 → 16,284 | 1.070× [0.950, 1.217] | 17,419 → 15,532 | 0.943× [0.795, 0.994] | 12,947 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 289.167,78 → 253.177,38 | 0.876× [0.749, 1.477] | 313.322,47 → 320.841,89 | 1.013× [0.598, 1.027] | 46.403,28 |
| Riapertura | ms | 0,378 → 0,393 | 1.040× [1.037, 1.324] | 0,383 → 0,374 | 0.997× [0.802, 1.070] | 1,041 |
| Transazione con rollback | µs | 69,708 → 79,041 | 1.145× [1.049, 1.271] | 71,750 → 70,875 | 0.988× [0.721, 1.033] | 25,542 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 27.796,93 → 28.415,87 | 1.007× [0.976, 1.203] | 25.828,71 → 27.681,51 | 1.042× [1.037, 1.072] | 7.338,56 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,113 → 0,112 | 0.990× [0.986, 1.014] | 0,116 → 0,118 | 0.961× [0.923, 1.066] | 24,797 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.000× [0.889, 1.161] | 0,001 → 0,001 | 1.080× [1.042, 1.087] | 23,452 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000958 → 0,000917 | 0.957× [0.827, 1.182] | 0,000875 → 0,000917 | 1.048× [0.952, 1.227] | 23,437 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 0.953× [0.938, 1.008] | 0,005 → 0,005 | 1.063× [0.956, 1.136] | 24,180 |
| Equi-JOIN · prima chiamata | µs | 82,875 → 90,042 | 1.064× [0.977, 1.390] | 85,459 → 86,417 | 0.992× [0.806, 1.011] | 39,208 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 15,958 → 15,625 | 0.850× [0.843, 1.197] | 16,125 → 14,291 | 0.928× [0.862, 1.023] | 16,917 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,458 → 12,750 | 0.933× [0.919, 1.071] | 13,291 → 12,375 | 0.946× [0.897, 1.003] | 15,291 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 27,959 → 27,250 | 0.963× [0.942, 1.058] | 30,750 → 27,709 | 0.933× [0.731, 1.042] | 21 |
| SUM filtrata · prima chiamata | ms | 86,776 → 85,152 | 0.982× [0.977, 0.988] | 82,546 → 81,576 | 1.002× [0.988, 1.025] | 58,007 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.000× [0.870, 1.071] | 0,002 → 0,002 | 0.916× [0.815, 1.022] | 60,027 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 0.923× [0.854, 1.108] | 0,002 → 0,002 | 0.976× [0.907, 1.000] | 57,887 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,031 → 0,031 | 1.022× [0.975, 1.035] | 0,034 → 0,030 | 0.999× [0.600, 1.006] | 60,106 |
| GROUP BY COUNT · prima chiamata | ms | 106,709 → 105,082 | 0.985× [0.967, 1.057] | 94,013 → 89,430 | 0.999× [0.898, 1.013] | 210,754 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 0.863× [0.857, 0.923] | 0,003 → 0,003 | 0.920× [0.837, 1.026] | 210,146 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.956× [0.886, 0.985] | 0,003 → 0,003 | 0.971× [0.970, 1.048] | 208,761 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,028 → 0,028 | 1.015× [0.738, 2.172] | 0,031 → 0,031 | 0.868× [0.827, 1.014] | 211,113 |
| Ricerca puntuale · prima chiamata | µs | 74,708 → 86,708 | 1.161× [1.066, 1.517] | 152,042 → 154,416 | 1.002× [0.866, 1.027] | 77,166 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 → 2,250 | 0.900× [0.813, 1.000] | 2,333 → 2,334 | 1.018× [0.947, 1.037] | 20,792 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 → 2,042 | 0.979× [0.908, 0.980] | 2,084 → 2,084 | 1.000× [0.980, 1.080] | 19,833 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 7,291 → 10,708 | 1.469× [0.671, 1.791] | 6,792 → 6,625 | 1.032× [0.957, 2.555] | 23,125 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 129,250 → 128 | 0.990× [0.921, 1.193] | 337,708 → 297,167 | 0.910× [0.791, 0.927] | 167,375 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 35,500 → 32,375 | 0.908× [0.892, 0.972] | 35,917 → 32,625 | 0.906× [0.860, 1.008] | 134,375 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 32,042 → 31,083 | 0.969× [0.964, 0.970] | 32,708 → 31,416 | 0.972× [0.940, 0.991] | 133 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 43,333 → 46,125 | 1.064× [0.735, 1.273] | 44,541 → 49,709 | 1.106× [0.913, 1.116] | 141,833 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14,016 → 14 | 0.999× [0.998, 1.001] | 14,094 → 14 | 0.996× [0.993, 1.003] | 9,531 |
| Picco RSS, consolidamento | MiB | — | — | 14,375 → 14,406 | 1.002× [1.001, 1.009] | — |
| Picco RSS, caricamento sql | MiB | 8,203 → 8,188 | 0.998× [0.998, 1.006] | 8,281 → 8,188 | 0.992× [0.989, 1.008] | 9,531 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,20 → 252,20 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,578 → 6,562 | 0.998× [0.995, 1.002] | 6,578 → 6,562 | 0.998× [0.995, 1.002] | 6,562 |
| Picco RSS | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,859 |
| Picco RSS, riapertura | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,859 |
| Picco RSS, transazione con rollback | MiB | 15,156 → 15,094 | 0.999× [0.986, 1.003] | 15,703 → 15,688 | 0.996× [0.988, 1.005] | 11,859 |
| RSS corrente | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,750 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,185 → 4,185 | 1.000× [1.000, 1.000] | 4,358 → 4,358 | 1.000× [0.982, 1.012] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,374 → 2,374 | 1.000× [1.000, 1.000] | 4,580 → 4,580 | 1.000× [0.982, 1.012] | 0,881 |
| Potenza media attribuita | W | 1,3631 → 1,3402 | 0.994× [0.970, 1.000] | 1,2959 → 1,3162 | 1.010× [1.004, 1.025] | 1,3057 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 108 → 104 | 0.934× [0.926, 0.981] | 172 → 152 | 0.911× [0.709, 1.007] | 63 |
| CPU totale per riga logica del carico | ns/riga | 3.573,09 → 3.484,04 | 0.960× [0.946, 0.988] | 4.708,36 → 4.436,16 | 0.958× [0.938, 0.960] | 5.089,13 |
| CPU di sistema | ms | 495,842 → 427,925 | 0.875× [0.851, 0.893] | 947,225 → 822,770 | 0.890× [0.867, 0.904] | 755,012 |
| CPU totale | s | 3,573 → 3,484 | 0.960× [0.946, 0.988] | 4,708 → 4,436 | 0.958× [0.938, 0.960] | 5,089 |
| CPU utente | s | 3,077 → 3,056 | 0.978× [0.957, 1.003] | 3,760 → 3,608 | 0.974× [0.950, 0.981] | 4,336 |
| Occupazione CPU del processo | % | 98,35 → 98,31 | 1.000× [0.998, 1.002] | 98,32 → 98,36 | 1.000× [1.000, 1.001] | 99,40 |
| RSS corrente a fine telemetria | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,734 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,531 → 0,531 | 1.000× [1.000, 1.000] | 1,024 → 1,024 | 1.000× [0.982, 1.012] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 149,270 → 153,316 | 1.041× [1.014, 1.055] | 218,939 → 230,170 | 1.044× [1.023, 1.079] | 39,379 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,962 → 4,743 | 0.955× [0.948, 0.956] | 6,182 → 5,945 | 0.964× [0.962, 0.968] | 6,685 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.961,53 → 4.743,08 | 0.955× [0.948, 0.956] | 6.181,58 → 5.945,48 | 0.964× [0.962, 0.968] | 6.685,09 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 629 → 627 | 0.998× [0.981, 1.006] | 665 → 663 | 0.991× [0.984, 1.008] | 424 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 15,188 → 15,156 | 0.999× [0.988, 1.004] | 15,750 → 15,719 | 0.994× [0.989, 1.005] | 11,859 |
| Intervallo wall della telemetria | s | 3,640 → 3,544 | 0.961× [0.948, 0.986] | 4,788 → 4,517 | 0.958× [0.938, 0.960] | 5,122 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 82,96 → 83,26 | 1.061× [0.977, 1.062] | 82,78 → 84,82 | 1.025× [0.985, 1.043] | 88,27 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.120,40 → 1.095,68 | 0.978× [0.973, 0.980] | 1.121,48 → 1.117,73 | 1.007× [0.988, 1.073] | 49.557,01 |
| DELETE batch · frequenza di servizio | op/s | 77,01 → 77,49 | 1.055× [0.977, 1.057] | 77,22 → 79,03 | 1.023× [0.985, 1.045] | 88,10 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 94,45 → 94,37 | 1.029× [0.990, 1.051] | 98,29 → 100,37 | 1.021× [0.991, 1.051] | 87,33 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.404,51 → 3.518,32 | 0.989× [0.976, 1.043] | 3.515,12 → 3.533,13 | 1.005× [0.961, 1.037] | 17.349,06 |
| INSERT batch · frequenza di servizio | op/s | 91,89 → 91,92 | 1.029× [0.990, 1.049] | 95,70 → 97,59 | 1.021× [0.991, 1.050] | 86,89 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 80,74 → 83,99 | 1.043× [1.009, 1.097] | 84,02 → 85,06 | 1.012× [0.995, 1.049] | 88,41 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 640,88 → 638,35 | 1.002× [0.952, 1.056] | 641,02 → 664,38 | 1.048× [0.998, 1.056] | 30.718,03 |
| UPDATE batch · frequenza di servizio | op/s | 71,70 → 74,74 | 1.038× [1.002, 1.092] | 74,19 → 75,40 | 1.016× [1.002, 1.043] | 88,14 |
| Consolidamento | ms | 0 → 0 | — | 13,981 → 11,944 | 0.809× [0.794, 0.931] | 0 |
| Commit in preparazione | ms | 18,960 → 18,178 | 0.959× [0.857, 1.059] | 16,450 → 17,189 | 1.052× [0.793, 1.060] | 8,545 |
| Caricamento in preparazione | ms | 1,823 → 1,666 | 0.853× [0.845, 0.941] | 1,705 → 1,609 | 0.944× [0.897, 1.017] | 0,517 |
| Preparazione | ms | 34,122 → 32,805 | 0.946× [0.877, 0.991] | 47,446 → 42,270 | 0.943× [0.881, 0.956] | 19,058 |
| Apertura e schema in preparazione | ms | 14,240 → 13,025 | 0.915× [0.786, 1.089] | 13,032 → 12,383 | 0.952× [0.950, 1.004] | 9,783 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 96,41 → 94,25 | 1.046× [0.923, 1.054] | 98,21 → 96,76 | 0.995× [0.985, 1.050] | 86,31 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 23.790,64 → 24.681,74 | 1.047× [0.978, 1.048] | 19.471,51 → 20.055,65 | 1.048× [0.927, 1.193] | 90.052,77 |
| DELETE singolo · frequenza di servizio | op/s | 96,02 → 93,90 | 1.046× [0.923, 1.054] | 97,72 → 96,23 | 0.995× [0.985, 1.050] | 86,21 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 95,31 → 96,44 | 1.052× [1.010, 1.082] | 97,64 → 97,99 | 1.008× [0.991, 1.077] | 89,51 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 16.865,42 → 17.340,65 | 1.003× [0.989, 1.063] | 17.257,62 → 17.820,02 | 1.026× [0.966, 1.033] | 72.745,10 |
| INSERT singolo · frequenza di servizio | op/s | 94,79 → 95,92 | 1.052× [1.010, 1.082] | 97,10 → 97,45 | 1.008× [0.991, 1.077] | 89,39 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,36 → 94,18 | 1.040× [0.998, 1.044] | 98,41 → 96,70 | 0.986× [0.979, 1.052] | 88,34 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 11.506,98 → 12.009,55 | 1.056× [1.023, 1.060] | 11.931,80 → 12.268,19 | 1.030× [0.944, 1.054] | 59.363,32 |
| UPDATE singolo · frequenza di servizio | op/s | 93,59 → 93,45 | 1.040× [0.999, 1.044] | 97,60 → 95,95 | 0.987× [0.978, 1.052] | 88,20 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 12,817 → 12,571 | 0.945× [0.933, 1.041] | 12,614 → 12,442 | 0.986× [0.937, 1.019] | 10,969 |
| DELETE batch · P95 | ms | 15,415 → 15,573 | 0.965× [0.949, 1.020] | 15,405 → 14,740 | 0.960× [0.957, 0.974] | 12,023 |
| DELETE batch · P99 | ms | 17,545 → 16,255 | 0.950× [0.881, 1.028] | 17,011 → 15,302 | 0.900× [0.831, 0.951] | 17,709 |
| DELETE batch · minimo dei campioni | ms | 10,630 → 10,599 | 0.990× [0.910, 1.106] | 10,666 → 10,625 | 1.004× [0.994, 1.017] | 9,929 |
| DELETE batch · massimo dei campioni | ms | 17,838 → 16,345 | 0.935× [0.851, 1.028] | 17,293 → 16,614 | 0.890× [0.872, 1.143] | 17,949 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,910 → 11,833 | 0.934× [0.926, 1.038] | 11,870 → 11,741 | 0.989× [0.935, 1.018] | 10,947 |
| DELETE batch, commit e checkpoint · P95 | ms | 14,006 → 14,212 | 0.974× [0.934, 1.015] | 13,981 → 13,574 | 0.971× [0.953, 0.974] | 11,996 |
| DELETE batch, commit e checkpoint · P99 | ms | 16,031 → 14,775 | 0.942× [0.835, 1.022] | 15,472 → 14,235 | 0.901× [0.817, 1.004] | 17,697 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,048 → 10,001 | 0.999× [0.887, 1.120] | 10,078 → 9,949 | 1.002× [0.967, 1.020] | 9,906 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 16,315 → 15,183 | 0.931× [0.840, 1.027] | 15,795 → 15,144 | 0.899× [0.847, 1.213] | 17,927 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 756,646 → 761,896 | 0.982× [0.910, 1.007] | 755,374 → 757,854 | 1.004× [0.974, 1.010] | 21,062 |
| DELETE batch, esecuzione · P95 | ms | 1,528 → 1,537 | 1.003× [1.000, 1.010] | 1,514 → 1,512 | 1.005× [0.986, 1.006] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 1,543 → 1,573 | 1.017× [1.003, 1.024] | 1,535 → 1,528 | 0.992× [0.987, 1.002] | 0,027 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 578 → 575,875 | 0.999× [0.990, 1.001] | 576,792 → 573,542 | 0.995× [0.985, 0.999] | 6,666 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,559 → 1,574 | 1.010× [1.004, 1.014] | 1,540 → 1,533 | 0.996× [0.974, 1.008] | 0,031 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 10,738 → 10,777 | 0.977× [0.946, 1.008] | 10,341 → 10,084 | 0.961× [0.949, 1.011] | 11,878 |
| INSERT batch · P95 | ms | 12,675 → 12,213 | 0.964× [0.963, 0.969] | 11,799 → 11,565 | 0.944× [0.930, 0.987] | 11,944 |
| INSERT batch · P99 | ms | 13,024 → 12,952 | 0.968× [0.807, 1.105] | 12,469 → 12,039 | 0.965× [0.924, 1.042] | 15,020 |
| INSERT batch · minimo dei campioni | ms | 8,514 → 8,487 | 1.040× [0.895, 1.057] | 9,029 → 8,704 | 0.964× [0.889, 0.970] | 9,885 |
| INSERT batch · massimo dei campioni | ms | 13,504 → 13,229 | 0.980× [0.714, 1.136] | 12,759 → 12,159 | 0.927× [0.910, 0.962] | 16,007 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,443 → 10,501 | 0.975× [0.944, 1.008] | 10,087 → 9,737 | 0.955× [0.952, 1.012] | 11,818 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,424 → 11,808 | 0.958× [0.947, 0.960] | 11,547 → 11,318 | 0.954× [0.927, 0.986] | 11,890 |
| INSERT batch, commit e checkpoint · P99 | ms | 12,699 → 12,651 | 0.976× [0.802, 1.097] | 12,041 → 11,699 | 0.957× [0.918, 1.019] | 14,959 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,226 → 8,250 | 1.040× [0.894, 1.057] | 8,794 → 8,459 | 0.963× [0.850, 0.967] | 9,846 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,954 → 12,972 | 0.979× [0.712, 1.131] | 12,443 → 11,871 | 0.926× [0.900, 0.963] | 15,943 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 277,625 → 279,542 | 1.010× [1.007, 1.017] | 276,396 → 275,062 | 0.979× [0.967, 0.999] | 58,938 |
| INSERT batch, esecuzione · P95 | µs | 546,083 → 426,458 | 0.994× [0.746, 1.218] | 408,792 → 467,458 | 1.171× [0.842, 1.342] | 69,083 |
| INSERT batch, esecuzione · P99 | µs | 559,917 → 554,209 | 0.989× [0.963, 0.990] | 566,458 → 557,791 | 1.003× [0.979, 1.006] | 72,166 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 204,042 → 205,292 | 1.014× [0.989, 1.021] | 202,542 → 202,958 | 0.993× [0.983, 1.013] | 19,584 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 560,583 → 572,250 | 1.021× [0.980, 1.099] | 573,667 → 573,375 | 1.006× [0.991, 1.008] | 75,708 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 13,494 → 12,960 | 0.948× [0.918, 1.023] | 13,066 → 13,077 | 1.002× [0.939, 1.020] | 11,038 |
| UPDATE batch · P95 | ms | 16,402 → 15,999 | 0.972× [0.915, 0.975] | 16,647 → 15,581 | 0.973× [0.936, 0.998] | 11,971 |
| UPDATE batch · P99 | ms | 18,506 → 16,610 | 0.889× [0.873, 1.012] | 17,313 → 16,909 | 0.968× [0.877, 0.994] | 12,124 |
| UPDATE batch · minimo dei campioni | ms | 11,551 → 11,024 | 0.971× [0.928, 1.006] | 11,026 → 10,992 | 0.999× [0.995, 1.041] | 9,930 |
| UPDATE batch · massimo dei campioni | ms | 18,533 → 19,822 | 1.070× [0.962, 1.156] | 17,449 → 17,058 | 0.974× [0.784, 1.064] | 14,969 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,241 → 11,737 | 0.949× [0.914, 0.997] | 11,686 → 11,526 | 0.986× [0.926, 1.009] | 11,004 |
| UPDATE batch, commit e checkpoint · P95 | ms | 14,209 → 13,733 | 0.947× [0.905, 0.967] | 14,302 → 13,306 | 0.969× [0.930, 0.971] | 11,941 |
| UPDATE batch, commit e checkpoint · P99 | ms | 16,132 → 14,273 | 0.876× [0.801, 1.105] | 14,983 → 14,580 | 0.971× [0.828, 0.994] | 12,091 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,440 → 9,934 | 0.977× [0.942, 0.989] | 10,044 → 10,074 | 1.003× [0.996, 1.067] | 9,898 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 16,194 → 18,592 | 1.148× [0.984, 1.252] | 15,125 → 14,757 | 0.985× [0.759, 1.160] | 14,946 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,244 → 1,291 | 1.017× [0.951, 1.098] | 1,241 → 1,193 | 0.969× [0.936, 0.996] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 2,356 → 2,337 | 0.991× [0.986, 0.999] | 2,349 → 2,343 | 0.999× [0.996, 1.004] | 0,040 |
| UPDATE batch, esecuzione · P99 | ms | 2,373 → 2,350 | 0.990× [0.974, 0.997] | 2,365 → 2,353 | 0.995× [0.991, 1.001] | 0,044 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 895,083 → 897,083 | 1.002× [0.980, 1.004] | 899,250 → 892,500 | 0.996× [0.991, 0.997] | 10,750 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,393 → 2,359 | 0.984× [0.894, 0.999] | 2,384 → 2,356 | 0.987× [0.987, 1.000] | 0,071 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 10,113 → 10,806 | 0.986× [0.980, 1.084] | 9,921 → 9,954 | 0.997× [0.995, 1.003] | 11,872 |
| DELETE singolo · P95 | ms | 11,851 → 11,948 | 0.927× [0.927, 1.089] | 11,835 → 11,866 | 0.999× [0.920, 1.003] | 12,027 |
| DELETE singolo · P99 | ms | 12,962 → 12,916 | 0.996× [0.914, 1.400] | 12,845 → 12,759 | 1.072× [0.695, 1.230] | 13,729 |
| DELETE singolo · minimo dei campioni | ms | 8,849 → 8,842 | 0.901× [0.787, 1.018] | 8,708 → 8,743 | 1.004× [0.895, 1.147] | 10,060 |
| DELETE singolo · massimo dei campioni | ms | 16,729 → 15,923 | 0.952× [0.821, 1.390] | 14,939 → 14,769 | 0.989× [0.823, 1.469] | 15,918 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,083 → 10,773 | 0.987× [0.978, 1.084] | 9,885 → 9,927 | 0.998× [0.993, 1.005] | 11,855 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,821 → 11,917 | 0.928× [0.927, 1.090] | 11,779 → 11,835 | 1.005× [0.922, 1.071] | 12,014 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,932 → 12,889 | 0.997× [0.915, 1.401] | 12,814 → 12,727 | 1.075× [0.788, 1.142] | 13,714 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,814 → 8,808 | 0.901× [0.786, 1.019] | 8,677 → 8,710 | 1.004× [0.895, 1.148] | 10,051 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 16,669 → 15,894 | 0.953× [0.820, 1.388] | 13,807 → 13,433 | 0.973× [0.762, 1.467] | 15,905 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 35,833 → 33,958 | 0.948× [0.946, 0.961] | 34,584 → 32,166 | 1.012× [0.922, 1.013] | 11,542 |
| DELETE singolo, esecuzione · P95 | µs | 62,542 → 65,083 | 1.005× [0.955, 1.059] | 63,541 → 61,292 | 0.967× [0.963, 0.984] | 13,959 |
| DELETE singolo, esecuzione · P99 | µs | 64,959 → 72,583 | 1.050× [0.958, 1.143] | 69,083 → 66,209 | 0.991× [0.794, 1.069] | 15,166 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,500 → 21,750 | 1.010× [0.992, 1.029] | 21,917 → 21,875 | 0.992× [0.989, 0.998] | 3,500 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,066 → 0,075 | 1.107× [0.951, 1.126] | 1,132 → 1,163 | 1.180× [0.555, 1.195] | 0,017 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 10,501 → 10,344 | 0.948× [0.922, 0.987] | 10,118 → 10,045 | 0.993× [0.952, 1.006] | 10,991 |
| INSERT singolo · P95 | ms | 11,755 → 12,024 | 0.968× [0.957, 1.023] | 11,695 → 11,859 | 1.007× [0.889, 1.019] | 11,971 |
| INSERT singolo · P99 | ms | 12,244 → 12,580 | 1.023× [0.970, 1.143] | 12,351 → 12,543 | 0.997× [0.897, 1.324] | 12,984 |
| INSERT singolo · minimo dei campioni | ms | 8,871 → 7,374 | 0.831× [0.754, 1.039] | 8,967 → 7,891 | 0.878× [0.754, 1.005] | 9,999 |
| INSERT singolo · massimo dei campioni | ms | 12,817 → 14,199 | 1.028× [0.919, 1.108] | 14,458 → 14,007 | 0.969× [0.597, 1.294] | 17,931 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,441 → 10,297 | 0.949× [0.920, 0.989] | 10,065 → 9,990 | 0.993× [0.952, 1.009] | 10,975 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,724 → 11,975 | 0.965× [0.955, 1.021] | 11,618 → 11,814 | 1.010× [0.890, 1.019] | 11,956 |
| INSERT singolo, commit e checkpoint · P99 | ms | 12,158 → 12,507 | 1.025× [0.972, 1.138] | 12,266 → 12,496 | 1.002× [0.899, 1.329] | 12,974 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,818 → 7,323 | 0.830× [0.753, 1.038] | 8,916 → 7,843 | 0.878× [0.753, 1.005] | 9,993 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,785 → 14,163 | 1.033× [0.922, 1.108] | 14,370 → 13,934 | 0.970× [0.593, 1.299] | 17,915 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 52,396 → 50,875 | 0.998× [0.934, 1.016] | 51,167 → 50,270 | 1.002× [0.934, 1.113] | 14 |
| INSERT singolo, esecuzione · P95 | µs | 95,292 → 96,875 | 0.995× [0.929, 1.042] | 91,125 → 91,625 | 1.011× [0.986, 1.011] | 17,584 |
| INSERT singolo, esecuzione · P99 | µs | 109,542 → 115,375 | 0.990× [0.961, 1.064] | 99,833 → 99,083 | 0.992× [0.869, 1.021] | 20,041 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,541 → 29,959 | 1.018× [0.986, 1.041] | 28,792 → 29,625 | 1.029× [0.955, 1.073] | 4,292 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 111,375 → 117,916 | 0.998× [0.976, 1.059] | 100,542 → 103,625 | 1.030× [0.847, 1.031] | 21,584 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 10,511 → 10,522 | 0.960× [0.934, 1.001] | 10,186 → 10,379 | 1.011× [0.942, 1.019] | 11,192 |
| UPDATE singolo · P95 | ms | 12,209 → 11,938 | 0.978× [0.917, 1.003] | 11,651 → 11,689 | 1.003× [0.909, 1.036] | 11,983 |
| UPDATE singolo · P99 | ms | 12,919 → 12,958 | 1.005× [0.951, 1.331] | 12,975 → 12,169 | 0.968× [0.936, 0.984] | 12,929 |
| UPDATE singolo · minimo dei campioni | ms | 8,940 → 8,931 | 1.024× [0.965, 1.036] | 8,941 → 8,937 | 1.000× [0.966, 1.010] | 9,900 |
| UPDATE singolo · massimo dei campioni | ms | 15,735 → 13,959 | 0.887× [0.786, 1.327] | 15,922 → 15,109 | 0.962× [0.949, 0.988] | 12,959 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,425 → 10,437 | 0.956× [0.934, 1.001] | 10,110 → 10,282 | 1.014× [0.943, 1.017] | 11,176 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,054 → 11,869 | 0.985× [0.917, 1.006] | 11,586 → 11,623 | 1.003× [0.908, 1.040] | 11,964 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,823 → 12,832 | 1.005× [0.954, 1.335] | 12,765 → 12,057 | 0.968× [0.938, 0.994] | 12,913 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 8,855 → 8,848 | 1.024× [0.966, 1.036] | 8,856 → 8,847 | 0.999× [0.970, 1.012] | 9,880 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 15,672 → 13,841 | 0.883× [0.786, 1.337] | 15,858 → 14,962 | 0.966× [0.943, 0.989] | 12,944 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 78,792 → 78,250 | 0.990× [0.971, 0.993] | 77,542 → 77,542 | 1.009× [0.966, 1.054] | 16,479 |
| UPDATE singolo, esecuzione · P95 | µs | 153,125 → 148,875 | 0.984× [0.947, 1.011] | 148,167 → 144,042 | 0.986× [0.972, 1.206] | 24,459 |
| UPDATE singolo, esecuzione · P99 | µs | 159,708 → 158,750 | 0.996× [0.913, 1.010] | 152,250 → 159,917 | 1.026× [1.010, 1.050] | 28,167 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 52,584 → 53,500 | 1.022× [1.016, 1.039] | 52,958 → 53,459 | 1.005× [0.998, 1.009] | 5,125 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 204,125 → 183,250 | 1.038× [0.811, 1.092] | 165,167 → 164,375 | 0.995× [0.716, 1.055] | 29,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,172 → 80,312 | 1.000× [0.999, 1.002] | 80,484 → 80,859 | 1.002× [1.000, 1.009] | 0,020 |
| File principale | MiB | 75,500 → 75,500 | 1.000× [1.000, 1.000] | 75,812 → 75,812 | 1.000× [1.000, 1.000] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,315 → 1,315 | 1.000× [1.000, 1.000] | 1,311 → 1,311 | 1.000× [1.000, 1.000] | 600,800 |
| Potenza media attribuita | W | 0,0634 → 0,0645 | 0.978× [0.969, 1.061] | 0,0675 → 0,0714 | 1.058× [0.900, 1.118] | 0,0060 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 7.885 → 7.825 | 0.992× [0.983, 1.006] | 7.829 → 7.836 | 1.001× [0.996, 1.019] | 8.315 |
| CPU di sistema | ms | 717,947 → 709,873 | 0.989× [0.961, 1.022] | 690,588 → 675,164 | 0.978× [0.959, 1.032] | 346,219 |
| CPU totale | s | 1,590 → 1,559 | 0.981× [0.976, 1.007] | 1,551 → 1,515 | 0.970× [0.970, 1.004] | 0,391 |
| CPU utente | ms | 860,848 → 849,305 | 0.994× [0.966, 0.998] | 860,129 → 838,430 | 0.978× [0.964, 0.982] | 44,798 |
| Occupazione CPU del processo | % | 21,59 → 21,41 | 1.023× [0.992, 1.034] | 21,32 → 21,30 | 1.004× [0.969, 1.019] | 5,82 |
| RSS corrente a fine telemetria | MiB | 10,328 → 10,141 | 0.985× [0.982, 0.988] | 10,484 → 10,312 | 0.982× [0.971, 0.985] | 7,141 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 99,250 → 99,250 | 1.000× [1.000, 1.000] | 99,410 → 99,410 | 1.000× [1.000, 1.000] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 13,431 → 13,508 | 1.043× [0.985, 1.060] | 13,767 → 13,757 | 0.999× [0.999, 1.051] | 1,748 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 478,964 → 460,673 | 0.983× [0.938, 1.001] | 487,594 → 491,176 | 1.059× [0.901, 1.064] | 40,057 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 138 → 141 | 1.022× [0.993, 1.060] | 140 → 132 | 0.950× [0.878, 0.957] | 35 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,328 → 10,141 | 0.985× [0.982, 0.988] | 10,484 → 10,312 | 0.982× [0.971, 0.985] | 7,141 |
| Intervallo wall della telemetria | s | 7,390 → 7,348 | 0.959× [0.943, 1.015] | 7,221 → 7,226 | 1.001× [0.951, 1.001] | 6,713 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 83,25 → 81,40 | 0.953× [0.948, 1.020] | 85,91 → 84,40 | 0.980× [0.958, 1.019] | 86,68 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.264,63 → 1.098,97 | 0.863× [0.785, 1.079] | 1.181,29 → 1.258,01 | 1.053× [0.991, 1.226] | 49.745,92 |
| DELETE batch · frequenza di servizio | op/s | 77,42 → 75,75 | 0.961× [0.937, 1.009] | 80,08 → 79,62 | 0.980× [0.964, 1.031] | 86,52 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 99,70 → 92,18 | 0.920× [0.882, 1.037] | 98,07 → 94,56 | 0.964× [0.912, 1.041] | 87,89 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.743,30 → 3.623,00 | 0.934× [0.910, 1.045] | 3.592,25 → 3.853,75 | 1.053× [1.024, 1.073] | 17.937,88 |
| INSERT batch · frequenza di servizio | op/s | 97,20 → 89,95 | 0.921× [0.886, 1.034] | 95,46 → 92,29 | 0.967× [0.915, 1.041] | 87,46 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 85,23 → 81,47 | 0.961× [0.936, 1.007] | 83,86 → 81,36 | 0.995× [0.966, 1.002] | 88,21 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 734,64 → 741,13 | 0.990× [0.958, 1.055] | 752,25 → 728,81 | 0.969× [0.926, 1.133] | 29.906,59 |
| UPDATE batch · frequenza di servizio | op/s | 76,52 → 73,00 | 0.970× [0.941, 1.002] | 75,44 → 73,10 | 0.995× [0.966, 1.008] | 87,93 |
| Consolidamento | ms | 0 → 0 | — | 18,014 → 17,992 | 0.998× [0.945, 1.106] | 0 |
| Commit in preparazione | ms | 19,327 → 19,243 | 1.000× [0.922, 1.053] | 19,319 → 19,854 | 1.026× [0.931, 1.054] | 8,210 |
| Caricamento in preparazione | ms | 3,752 → 3,730 | 0.991× [0.878, 1.208] | 3,660 → 4,138 | 1.105× [0.988, 1.150] | 4,796 |
| Preparazione | ms | 36,574 → 37,060 | 1.032× [0.929, 1.080] | 55,491 → 55,385 | 1.006× [0.993, 1.034] | 22,095 |
| Apertura e schema in preparazione | ms | 12,510 → 13,987 | 1.029× [0.959, 1.147] | 13,306 → 13,419 | 0.977× [0.959, 1.072] | 8,918 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 98,24 → 91,34 | 0.958× [0.808, 0.996] | 92,63 → 92,91 | 0.999× [0.955, 1.049] | 88,65 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 27.813,16 → 24.607,84 | 0.930× [0.772, 0.932] | 3.325,02 → 2.849,73 | 0.875× [0.777, 1.018] | 85.378,50 |
| DELETE singolo · frequenza di servizio | op/s | 97,89 → 91,00 | 0.958× [0.808, 0.996] | 89,66 → 89,70 | 0.995× [0.948, 1.048] | 88,54 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 95,61 → 93,15 | 0.972× [0.929, 1.032] | 96,21 → 96,21 | 0.994× [0.968, 1.000] | 87,69 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 19.382,23 → 19.011,35 | 0.922× [0.895, 1.033] | 20.376,12 → 20.604,45 | 0.960× [0.921, 1.122] | 70.953,44 |
| INSERT singolo · frequenza di servizio | op/s | 95,18 → 92,67 | 0.972× [0.929, 1.032] | 95,75 → 95,72 | 0.994× [0.969, 1.000] | 87,57 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 98,24 → 92,70 | 0.944× [0.878, 1.074] | 97,49 → 92,67 | 0.949× [0.941, 1.087] | 89,08 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.140,21 → 11.549,57 | 0.880× [0.780, 1.003] | 12.075,79 → 12.236,47 | 1.012× [0.986, 1.108] | 46.802,02 |
| UPDATE singolo · frequenza di servizio | op/s | 97,50 → 91,96 | 0.943× [0.877, 1.074] | 96,73 → 91,97 | 0.950× [0.942, 1.087] | 88,89 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 12,227 → 13,082 | 1.043× [1.002, 1.073] | 12,126 → 12,375 | 1.034× [0.950, 1.036] | 11,023 |
| DELETE batch · P95 | ms | 14,677 → 15,763 | 1.070× [1.055, 1.147] | 14,887 → 14,610 | 1.061× [0.929, 1.086] | 12,793 |
| DELETE batch · minimo dei campioni | ms | 11,014 → 10,819 | 1.003× [0.913, 1.083] | 10,787 → 10,119 | 0.949× [0.938, 1.000] | 10,004 |
| DELETE batch · massimo dei campioni | ms | 15,540 → 16,729 | 1.029× [0.846, 1.082] | 15,696 → 14,637 | 1.003× [0.909, 1.195] | 14,983 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,570 → 12,068 | 1.029× [0.975, 1.083] | 11,410 → 11,752 | 1.030× [0.968, 1.055] | 11,006 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,168 → 14,234 | 1.075× [1.012, 1.100] | 14,080 → 13,330 | 1.013× [0.940, 1.043] | 12,760 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,425 → 10,216 | 1.011× [0.911, 1.079] | 10,114 → 9,518 | 0.941× [0.929, 1.007] | 9,978 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 14,146 → 15,214 | 1.033× [0.794, 1.083] | 14,257 → 13,681 | 1.043× [0.960, 1.254] | 14,969 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 687,104 → 764,417 | 1.131× [0.994, 1.132] | 765,229 → 679,771 | 0.907× [0.866, 0.995] | 21,417 |
| DELETE batch, esecuzione · P95 | ms | 1,088 → 1,529 | 1.406× [1.004, 1.709] | 1,495 → 1,497 | 1.001× [0.591, 1.478] | 0,027 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 583,584 → 585,541 | 1.006× [0.995, 1.012] | 590,083 → 584,791 | 0.994× [0.982, 1.004] | 7,375 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,512 → 1,549 | 1.023× [1.019, 1.042] | 1,526 → 1,531 | 1.004× [0.722, 1.028] | 0,028 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,181 → 10,925 | 1.090× [0.965, 1.112] | 10,557 → 11,083 | 1.034× [0.952, 1.125] | 11,007 |
| INSERT batch · P95 | ms | 11,782 → 11,973 | 1.057× [1.016, 1.097] | 11,243 → 11,897 | 1.052× [0.992, 1.058] | 11,965 |
| INSERT batch · minimo dei campioni | ms | 8,910 → 9,177 | 1.009× [0.926, 1.133] | 8,976 → 8,920 | 0.989× [0.965, 1.001] | 10,854 |
| INSERT batch · massimo dei campioni | ms | 11,838 → 12,864 | 1.019× [1.016, 1.178] | 11,942 → 11,965 | 1.024× [0.931, 1.063] | 15,036 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 9,943 → 10,672 | 1.093× [0.957, 1.116] | 10,232 → 10,852 | 1.042× [0.956, 1.131] | 10,950 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,474 → 11,736 | 1.059× [1.023, 1.104] | 11,001 → 11,593 | 1.054× [0.985, 1.066] | 11,890 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,678 → 8,924 | 1.006× [0.927, 1.139] | 8,744 → 8,633 | 0.987× [0.957, 1.003] | 10,782 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,552 → 12,558 | 1.018× [1.017, 1.183] | 11,668 → 11,674 | 1.031× [0.934, 1.059] | 14,969 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 255,812 → 282,063 | 1.103× [1.028, 1.184] | 271,084 → 251,854 | 0.920× [0.913, 1.105] | 59,666 |
| INSERT batch, esecuzione · P95 | µs | 336,375 → 340,250 | 1.024× [0.836, 1.086] | 337,291 → 311,584 | 0.901× [0.815, 0.924] | 74,166 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 210,584 → 210,042 | 1.002× [0.993, 1.013] | 207,291 → 207,041 | 0.999× [0.970, 1.020] | 24,125 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 427,625 → 354,167 | 0.958× [0.614, 1.429] | 562,167 → 412,958 | 0.837× [0.731, 0.997] | 84,084 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 12,881 → 13,205 | 1.031× [0.953, 1.057] | 13,053 → 13,526 | 1.023× [0.999, 1.036] | 11,048 |
| UPDATE batch · P95 | ms | 15,163 → 17,539 | 1.157× [1.004, 1.165] | 15,266 → 15,422 | 1.012× [0.936, 1.025] | 11,976 |
| UPDATE batch · minimo dei campioni | ms | 10,999 → 11,771 | 1.075× [0.907, 1.077] | 11,544 → 10,908 | 0.943× [0.925, 0.998] | 10,091 |
| UPDATE batch · massimo dei campioni | ms | 15,405 → 17,584 | 1.143× [1.022, 1.169] | 16,151 → 16,279 | 1.008× [0.994, 1.061] | 12,062 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 11,698 → 11,985 | 1.038× [0.939, 1.045] | 11,811 → 12,385 | 1.035× [1.020, 1.049] | 11,010 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,055 → 15,197 | 1.130× [1.037, 1.193] | 13,301 → 13,959 | 1.050× [0.993, 1.050] | 11,963 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,073 → 10,648 | 1.057× [0.905, 1.075] | 10,542 → 9,962 | 0.943× [0.939, 1.006] | 10,043 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,843 → 15,269 | 1.136× [1.026, 1.161] | 13,839 → 14,229 | 1.028× [0.978, 1.072] | 12,023 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,169 → 1,175 | 1.014× [1.001, 1.061] | 1,162 → 1,060 | 0.905× [0.891, 1.014] | 0,033 |
| UPDATE batch, esecuzione · P95 | ms | 2,321 → 2,322 | 1.000× [0.999, 1.001] | 2,322 → 2,321 | 1.000× [0.987, 1.006] | 0,045 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 906,375 → 909,750 | 1.004× [0.992, 1.008] | 908,541 → 898,916 | 0.994× [0.967, 0.994] | 12,334 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,322 → 2,345 | 1.010× [0.994, 1.014] | 2,323 → 2,322 | 0.999× [0.982, 1.009] | 0,056 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 9,948 → 10,886 | 1.088× [0.999, 1.246] | 9,993 → 10,888 | 1.090× [0.920, 1.100] | 11,051 |
| DELETE singolo · P95 | ms | 11,879 → 12,869 | 1.084× [1.002, 1.177] | 11,941 → 12,692 | 1.063× [0.702, 1.331] | 12,012 |
| DELETE singolo · minimo dei campioni | ms | 8,890 → 9,023 | 1.015× [0.912, 1.417] | 8,919 → 8,881 | 0.996× [0.917, 0.999] | 10,808 |
| DELETE singolo · massimo dei campioni | ms | 11,934 → 12,941 | 1.084× [1.076, 1.715] | 22,821 → 20,809 | 0.951× [0.825, 0.957] | 12,024 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 9,918 → 10,858 | 1.089× [0.999, 1.245] | 9,963 → 10,854 | 1.089× [0.921, 1.099] | 11,038 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,848 → 12,809 | 1.084× [1.002, 1.175] | 11,915 → 12,488 | 1.054× [0.701, 1.060] | 11,997 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,857 → 9,000 | 1.016× [0.912, 1.419] | 8,889 → 8,848 | 0.995× [0.917, 0.998] | 10,797 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,869 → 12,914 | 1.084× [1.076, 1.717] | 16,639 → 15,716 | 0.896× [0.831, 0.961] | 12,009 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 31,688 → 32,312 | 1.015× [0.999, 1.207] | 32,730 → 34,292 | 1.048× [0.871, 1.126] | 11,854 |
| DELETE singolo, esecuzione · P95 | µs | 60,084 → 61,292 | 1.020× [0.995, 1.261] | 63,167 → 65,375 | 1.050× [0.925, 1.127] | 14,708 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,292 → 22,791 | 0.996× [0.898, 1.083] | 25,583 → 21,916 | 0.855× [0.847, 0.971] | 3,958 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,061 → 0,078 | 1.290× [0.981, 1.305] | 5,319 → 6,347 | 1.156× [0.998, 1.331] | 0,020 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,179 → 10,737 | 1.068× [0.914, 1.087] | 10,524 → 10,495 | 1.004× [0.993, 1.052] | 11,138 |
| INSERT singolo · P95 | ms | 11,637 → 12,543 | 1.122× [1.021, 1.138] | 11,443 → 11,768 | 1.012× [0.994, 1.043] | 11,951 |
| INSERT singolo · minimo dei campioni | ms | 9,091 → 9,290 | 1.029× [0.889, 1.052] | 8,972 → 9,281 | 1.048× [0.973, 1.057] | 9,950 |
| INSERT singolo · massimo dei campioni | ms | 12,229 → 12,854 | 1.162× [0.744, 1.290] | 12,067 → 11,957 | 0.989× [0.940, 1.015] | 11,995 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,138 → 10,684 | 1.068× [0.913, 1.089] | 10,460 → 10,435 | 1.003× [0.992, 1.056] | 11,125 |
| INSERT singolo, commit e checkpoint · P95 | ms | 11,578 → 12,468 | 1.123× [1.022, 1.137] | 11,378 → 11,712 | 1.012× [0.995, 1.045] | 11,937 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,052 → 9,253 | 1.029× [0.889, 1.053] | 8,927 → 9,240 | 1.050× [0.973, 1.057] | 9,936 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,198 → 12,766 | 1.158× [0.740, 1.282] | 12,021 → 11,916 | 0.988× [0.938, 1.017] | 11,991 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 46,041 → 48,374 | 1.085× [1.017, 1.133] | 45,979 → 48,042 | 1.045× [0.809, 1.139] | 14,334 |
| INSERT singolo, esecuzione · P95 | µs | 85,042 → 87,500 | 1.029× [0.788, 1.204] | 69,334 → 84,167 | 0.957× [0.938, 1.396] | 17,666 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30,625 → 33,625 | 1.104× [1.037, 1.109] | 30,959 → 30,833 | 1.008× [0.866, 1.044] | 4,500 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 89,083 → 92,916 | 1.019× [0.881, 1.500] | 94,208 → 90,834 | 0.964× [0.921, 1.292] | 18,291 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 10,099 → 10,962 | 1.085× [0.930, 1.155] | 10,321 → 11,049 | 1.091× [0.920, 1.117] | 11,041 |
| UPDATE singolo · P95 | ms | 11,984 → 12,208 | 1.055× [0.935, 1.152] | 12,179 → 12,036 | 0.954× [0.872, 1.136] | 11,978 |
| UPDATE singolo · minimo dei campioni | ms | 8,784 → 9,402 | 1.070× [0.904, 1.133] | 9,311 → 8,853 | 0.953× [0.915, 0.996] | 10,027 |
| UPDATE singolo · massimo dei campioni | ms | 12,940 → 13,186 | 0.924× [0.781, 1.026] | 12,948 → 12,178 | 0.941× [0.899, 1.000] | 12,018 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,024 → 10,884 | 1.086× [0.932, 1.152] | 10,235 → 10,972 | 1.093× [0.919, 1.118] | 11,020 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,849 → 12,112 | 1.059× [0.936, 1.152] | 12,081 → 11,870 | 0.947× [0.870, 1.142] | 11,957 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 8,702 → 9,317 | 1.071× [0.902, 1.135] | 9,244 → 8,769 | 0.952× [0.910, 0.995] | 10,003 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,818 → 13,024 | 0.924× [0.774, 1.024] | 12,787 → 12,105 | 0.946× [0.905, 1.001] | 11,988 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 80,500 → 81,750 | 1.069× [0.955, 1.149] | 79,958 → 75,750 | 0.947× [0.861, 1.062] | 19,375 |
| UPDATE singolo, esecuzione · P95 | µs | 125,458 → 114,750 | 1.087× [0.849, 1.375] | 147,333 → 108 | 0.726× [0.633, 1.135] | 47,084 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 57,166 → 58,166 | 1.024× [0.956, 1.048] | 56,041 → 54,334 | 0.975× [0.914, 1.005] | 7,334 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 131,958 → 184,500 | 1.298× [1.244, 1.522] | 154,417 → 165,125 | 1.106× [0.972, 1.107] | 49,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 16,641 → 16,719 | 1.000× [0.997, 1.014] | 18,375 → 18,453 | 0.992× [0.972, 1.028] | 0,133 |
| File principale | MiB | 16,016 → 16,016 | 1.000× [1.000, 1.000] | 17,750 → 17,750 | 1.000× [1.000, 1.000] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,241 → 1,241 | 1.000× [1.000, 1.000] | 1,239 → 1,239 | 1.000× [1.000, 1.000] | 26,088 |
| Potenza media attribuita | W | 0,1028 → 0,0883 | 0.848× [0.716, 0.909] | 0,1098 → 0,1178 | 1.040× [1.038, 1.219] | 0,0079 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.567 → 1.568 | 1.000× [0.973, 1.019] | 1.573 → 1.575 | 1.001× [1.000, 1.002] | 1.539 |
| CPU di sistema | ms | 111,219 → 120,491 | 1.085× [1.083, 1.110] | 116,499 → 109,096 | 0.958× [0.902, 0.972] | 62,816 |
| CPU totale | ms | 379,763 → 400,167 | 1.067× [1.050, 1.142] | 393,674 → 364,277 | 0.951× [0.899, 0.958] | 75,949 |
| CPU utente | ms | 268,094 → 277,683 | 1.061× [1.036, 1.157] | 275,748 → 255,181 | 0.948× [0.898, 0.952] | 12,811 |
| Occupazione CPU del processo | % | 23,51 → 24,74 | 1.067× [0.954, 1.084] | 25,80 → 23,80 | 0.930× [0.922, 0.955] | 5,48 |
| RSS corrente a fine telemetria | MiB | 12,219 → 12,125 | 0.999× [0.977, 1.000] | 12,812 → 12,344 | 0.963× [0.961, 0.974] | 8,688 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,875 → 19,875 | 1.000× [1.000, 1.000] | 21,984 → 21,984 | 1.000× [1.000, 1.000] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 13,325 → 12,450 | 0.934× [0.908, 1.015] | 14,392 → 14,044 | 0.997× [0.970, 1.035] | 2,489 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 162,938 → 141,786 | 0.895× [0.766, 0.933] | 167,664 → 184,428 | 1.070× [1.043, 1.178] | 11,046 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 181 → 191 | 1.055× [0.920, 1.061] | 199 → 183 | 0.920× [0.883, 0.965] | 126 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,219 → 12,125 | 0.999× [0.977, 1.000] | 12,812 → 12,344 | 0.963× [0.961, 0.974] | 8,688 |
| Intervallo wall della telemetria | s | 1,492 → 1,596 | 1.070× [0.985, 1.101] | 1,528 → 1,565 | 1.003× [0.967, 1.031] | 1,392 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 88,97 → 86,26 | 1.045× [0.944, 1.089] | 90,87 → 84,43 | 0.929× [0.845, 1.283] | 83,68 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.630,25 → 1.636,66 | 1.007× [0.997, 1.007] | 1.620,02 → 1.639,19 | 1.012× [0.984, 1.018] | 106.666,67 |
| DELETE batch · frequenza di servizio | op/s | 84,34 → 81,94 | 1.043× [0.946, 1.085] | 86,04 → 80,29 | 0.933× [0.852, 1.269] | 83,61 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 91,41 → 90,89 | 0.994× [0.944, 1.201] | 98,85 → 91,59 | 0.941× [0.859, 1.001] | 83,78 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.480,68 → 4.461,52 | 1.007× [0.986, 1.013] | 4.460,69 → 4.409,06 | 0.980× [0.973, 1.008] | 36.144,58 |
| INSERT batch · frequenza di servizio | op/s | 89,59 → 89,07 | 0.994× [0.946, 1.197] | 96,72 → 89,74 | 0.941× [0.862, 1.000] | 83,58 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 85,67 → 80,59 | 0.941× [0.920, 1.172] | 88,62 → 82,18 | 0.907× [0.875, 1.069] | 86,08 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.078,67 → 1.079,10 | 0.998× [0.998, 1.002] | 1.063,53 → 1.062,81 | 1.001× [0.986, 1.013] | 39.151,71 |
| UPDATE batch · frequenza di servizio | op/s | 79,39 → 75,00 | 0.945× [0.926, 1.158] | 81,85 → 76,28 | 0.912× [0.884, 1.065] | 85,89 |
| Consolidamento | ms | 0 → 0 | — | 70,968 → 71,899 | 1.013× [0.972, 1.099] | 0 |
| Commit in preparazione | ms | 59,503 → 48,069 | 0.806× [0.806, 0.847] | 59,902 → 47,064 | 0.787× [0.769, 0.792] | 14,573 |
| Caricamento in preparazione | ms | 21,673 → 21,266 | 0.981× [0.977, 1.033] | 21,544 → 21,805 | 1.005× [0.992, 1.023] | 48,617 |
| Preparazione | ms | 93,712 → 81,953 | 0.875× [0.861, 0.894] | 167,742 → 154,848 | 0.920× [0.912, 0.972] | 73,208 |
| Apertura e schema in preparazione | ms | 12,496 → 12,613 | 0.920× [0.878, 1.018] | 14,377 → 13,888 | 0.962× [0.950, 1.098] | 10,046 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 94,55 → 97,59 | 1.032× [0.930, 1.488] | 43,42 → 48,52 | 1.117× [1.115, 1.296] | 83,68 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 39.713,53 → 40.540,54 | 1.002× [0.991, 1.061] | 63,99 → 66,47 | 1.003× [0.992, 1.057] | 95.489,70 |
| DELETE singolo · frequenza di servizio | op/s | 94,32 → 97,36 | 1.032× [0.930, 1.486] | 25,87 → 28,02 | 1.068× [1.063, 1.187] | 83,61 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 88,31 → 92,52 | 1.055× [0.860, 1.196] | 97,28 → 92,33 | 0.949× [0.904, 1.107] | 85,78 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 26.373,63 → 25.741,57 | 0.958× [0.916, 1.115] | 24.201,75 → 25.388,01 | 1.049× [0.844, 1.108] | 132.596,69 |
| INSERT singolo · frequenza di servizio | op/s | 87,99 → 92,19 | 1.055× [0.860, 1.196] | 96,89 → 91,99 | 0.950× [0.903, 1.107] | 85,72 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 90,88 → 90,95 | 0.983× [0.964, 1.214] | 96,66 → 94,27 | 0.944× [0.915, 1.003] | 86,29 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.657,23 → 10.770,37 | 1.007× [0.899, 1.014] | 9.010,15 → 9.105,84 | 1.011× [0.934, 1.052] | 85.409,25 |
| UPDATE singolo · frequenza di servizio | op/s | 90,21 → 90,19 | 0.982× [0.964, 1.212] | 95,63 → 93,30 | 0.945× [0.915, 1.004] | 86,19 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 12,137 → 11,967 | 0.933× [0.901, 1.018] | 11,648 → 12,612 | 1.104× [0.934, 1.154] | 11,970 |
| DELETE batch · minimo dei campioni | ms | 10,926 → 10,919 | 1.000× [0.997, 1.004] | 10,759 → 10,978 | 1.017× [0.949, 1.115] | 11,953 |
| DELETE batch · massimo dei campioni | ms | 12,508 → 12,948 | 0.944× [0.876, 1.147] | 11,858 → 13,522 | 1.161× [0.573, 1.246] | 11,988 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,525 → 11,359 | 0.930× [0.896, 1.019] | 11,020 → 11,977 | 1.112× [0.931, 1.161] | 11,960 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,308 → 10,306 | 1.000× [0.997, 1.004] | 10,134 → 10,368 | 1.020× [0.947, 1.123] | 11,940 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 11,890 → 12,338 | 0.942× [0.871, 1.154] | 11,250 → 12,910 | 1.169× [0.559, 1.258] | 11,975 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 612,125 → 610,667 | 0.995× [0.988, 1.001] | 616,375 → 609,917 | 0.990× [0.986, 1.017] | 9 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 611,291 → 609,167 | 0.997× [0.994, 1.001] | 608 → 608,833 | 1.001× [0.990, 1.018] | 8 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 616,791 → 613,167 | 0.994× [0.989, 1.005] | 624,958 → 611,417 | 0.974× [0.973, 1.015] | 12,042 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 10,977 → 11,037 | 1.005× [0.888, 1.057] | 10,478 → 10,828 | 1.079× [0.955, 1.130] | 11,965 |
| INSERT batch · minimo dei campioni | ms | 10,789 → 10,823 | 1.003× [0.831, 1.139] | 9,835 → 10,663 | 1.015× [1.009, 1.126] | 11,955 |
| INSERT batch · massimo dei campioni | ms | 11,743 → 11,632 | 0.991× [0.793, 1.009] | 10,705 → 11,939 | 1.098× [1.029, 1.221] | 11,984 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,755 → 10,807 | 1.005× [0.886, 1.059] | 10,251 → 10,601 | 1.081× [0.954, 1.134] | 11,939 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,573 → 10,597 | 1.002× [0.828, 1.142] | 9,611 → 10,434 | 1.014× [1.007, 1.129] | 11,920 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,523 → 11,408 | 0.990× [0.789, 1.010] | 10,488 → 11,720 | 1.099× [1.029, 1.227] | 11,955 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 223,083 → 225,333 | 1.002× [0.995, 1.032] | 223,333 → 226,625 | 1.010× [0.997, 1.016] | 25,500 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 219,708 → 217,792 | 0.991× [0.989, 1.006] | 217,833 → 220,292 | 1.016× [0.974, 1.029] | 23,291 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 228,416 → 227,083 | 0.988× [0.979, 1.004] | 230,458 → 237,500 | 1.037× [0.993, 1.048] | 34 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 12,439 → 13,282 | 1.076× [0.870, 1.090] | 12,197 → 12,960 | 1.104× [0.911, 1.114] | 11,985 |
| UPDATE batch · minimo dei campioni | ms | 12,277 → 12,424 | 1.034× [0.902, 1.049] | 11,233 → 12,362 | 1.100× [0.978, 1.106] | 10,998 |
| UPDATE batch · massimo dei campioni | ms | 13,160 → 14,018 | 1.065× [0.824, 1.100] | 13,262 → 14,006 | 1.071× [0.932, 1.188] | 12,012 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 11,499 → 12,347 | 1.080× [0.860, 1.099] | 11,279 → 11,991 | 1.113× [0.906, 1.122] | 11,966 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 11,356 → 11,498 | 1.037× [0.894, 1.052] | 10,307 → 11,439 | 1.110× [0.976, 1.114] | 10,960 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 12,229 → 13,098 | 1.071× [0.812, 1.107] | 12,301 → 13,074 | 1.076× [0.928, 1.204] | 11,998 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 924,583 → 925,583 | 1.000× [0.998, 1.001] | 933,542 → 931,542 | 0.998× [0.990, 1.018] | 18,792 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 922,250 → 920,500 | 0.999× [0.998, 1.002] | 926,292 → 922,375 | 0.996× [0.989, 1.016] | 13,125 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 931,334 → 934,125 | 1.003× [0.994, 1.010] | 961,042 → 968,792 | 1.004× [0.984, 1.008] | 37,417 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 10,872 → 9,996 | 0.919× [0.814, 1.102] | 9,967 → 10,880 | 1.009× [0.897, 1.101] | 11,980 |
| DELETE singolo · minimo dei campioni | ms | 10,044 → 9,977 | 0.993× [0.818, 1.021] | 9,010 → 9,926 | 1.010× [0.987, 1.106] | 11,916 |
| DELETE singolo · massimo dei campioni | ms | 10,890 → 10,842 | 0.996× [0.498, 1.103] | 95,411 → 86,192 | 0.903× [0.823, 0.926] | 11,987 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,849 → 9,972 | 0.919× [0.813, 1.102] | 9,944 → 10,855 | 1.008× [0.897, 1.101] | 11,972 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 10,019 → 9,950 | 0.993× [0.818, 1.022] | 8,980 → 9,902 | 1.010× [0.988, 1.107] | 11,896 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 10,864 → 10,818 | 0.996× [0.498, 1.103] | 50,188 → 41,004 | 0.819× [0.708, 0.846] | 11,981 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 25,584 → 23,625 | 0.923× [0.902, 0.997] | 25 → 25,167 | 0.985× [0.915, 1.024] | 6,875 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,750 → 22,792 | 0.987× [0.977, 1.033] | 22,875 → 23,250 | 1.000× [0.976, 1.022] | 4,875 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,026 → 0,027 | 1.042× [0.867, 1.144] | 46,833 → 45,086 | 0.997× [0.946, 1.008] | 0,019 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 11,748 → 10,982 | 0.935× [0.768, 1.204] | 10,751 → 10,839 | 1.058× [0.825, 1.111] | 11,943 |
| INSERT singolo · minimo dei campioni | ms | 9,984 → 10,006 | 0.935× [0.902, 1.206] | 9,465 → 9,980 | 1.054× [0.832, 1.209] | 11,061 |
| INSERT singolo · massimo dei campioni | ms | 11,868 → 11,554 | 0.974× [0.847, 1.092] | 11,535 → 11,792 | 1.044× [1.004, 1.070] | 11,994 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,709 → 10,947 | 0.935× [0.768, 1.205] | 10,717 → 10,806 | 1.057× [0.826, 1.111] | 11,937 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,951 → 9,974 | 0.935× [0.902, 1.207] | 9,429 → 9,944 | 1.055× [0.832, 1.208] | 11,053 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 11,837 → 11,503 | 0.972× [0.847, 1.092] | 11,491 → 11,742 | 1.043× [1.005, 1.072] | 11,984 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 36,708 → 35,167 | 0.922× [0.800, 1.051] | 36,167 → 35,708 | 0.987× [0.767, 1.409] | 7,500 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 32,416 → 31,250 | 0.960× [0.957, 1.024] | 32,209 → 32,708 | 1.013× [0.997, 1.101] | 5,375 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 45,375 → 49,959 | 1.101× [0.943, 1.308] | 52,583 → 49,959 | 0.950× [0.905, 1.081] | 9,459 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 10,975 → 10,987 | 1.001× [0.812, 1.056] | 10,497 → 10,399 | 1.035× [0.940, 1.056] | 11,997 |
| UPDATE singolo · minimo dei campioni | ms | 10,728 → 10,242 | 0.986× [0.815, 0.988] | 9,566 → 10,389 | 1.064× [0.938, 1.146] | 11,063 |
| UPDATE singolo · massimo dei campioni | ms | 11,553 → 11,603 | 1.065× [0.846, 1.065] | 11,403 → 12,409 | 1.097× [0.991, 1.172] | 12,010 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,910 → 10,928 | 1.002× [0.811, 1.047] | 10,291 → 10,324 | 1.036× [0.953, 1.055] | 11,979 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,604 → 10,180 | 0.992× [0.814, 0.997] | 9,505 → 10,192 | 1.061× [0.938, 1.131] | 11,054 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 11,496 → 11,547 | 1.057× [0.844, 1.065] | 11,240 → 12,206 | 1.086× [1.004, 1.175] | 12,000 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 64,542 → 62,416 | 0.973× [0.922, 0.998] | 67,667 → 64,167 | 1.042× [0.848, 1.245] | 13 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 56,833 → 57,667 | 1.013× [0.979, 1.044] | 57,833 → 59,958 | 1.037× [0.942, 1.111] | 8 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 158,417 → 155,500 | 0.995× [0.982, 1.244] | 208,417 → 205,334 | 0.988× [0.962, 0.999] | 14,875 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,047 → 10,047 | 1.000× [1.000, 1.000] | 26,094 → 26,094 | 1.000× [1.000, 1.000] | 1,195 |
| File principale | MiB | 10,047 → 10,047 | 1.000× [1.000, 1.000] | 26,094 → 26,094 | 1.000× [1.000, 1.000] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,323 → 0,323 | 1.000× [1.000, 1.000] | 1,177 → 1,177 | 1.000× [1.000, 1.000] | 0,399 |
| Potenza media attribuita | W | 0,7288 → 0,6885 | 0.945× [0.890, 1.103] | 0,8416 → 0,7610 | 0.886× [0.882, 0.992] | 0,0794 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 235 → 236 | 1.004× [0.992, 1.009] | 264 → 264 | 1.000× [0.992, 1.011] | 225 |
| CPU di sistema | ms | 20,130 → 21,609 | 1.073× [1.017, 1.113] | 41,192 → 40,388 | 0.980× [0.765, 1.088] | 6,233 |
| CPU totale | ms | 176,417 → 175,764 | 0.978× [0.976, 1.001] | 260,759 → 244,690 | 0.921× [0.906, 0.959] | 21,316 |
| CPU utente | ms | 156,390 → 151,880 | 0.970× [0.959, 0.992] | 220,626 → 204,675 | 0.932× [0.910, 0.936] | 15,083 |
| Occupazione CPU del processo | % | 48,48 → 48,11 | 0.991× [0.948, 1.115] | 58,87 → 55,73 | 0.940× [0.925, 0.995] | 9,19 |
| RSS corrente a fine telemetria | MiB | 26,078 → 25,984 | 0.997× [0.996, 0.998] | 26,297 → 26,188 | 0.998× [0.992, 0.998] | 23,562 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,250 → 3,250 | 1.000× [1.000, 1.000] | 30,703 → 30,703 | 1.000× [1.000, 1.000] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,932 → 9,075 | 1.016× [0.970, 1.114] | 69,469 → 69,931 | 1.004× [0.980, 1.099] | 2,086 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 265,185 → 246,572 | 0.930× [0.918, 0.990] | 371,982 → 334,095 | 0.900× [0.883, 0.903] | 18,133 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 811 → 812 | 0.998× [0.995, 1.007] | 801 → 806 | 1.010× [0.991, 1.012] | 989 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 26,078 → 25,984 | 0.997× [0.996, 0.998] | 26,297 → 26,188 | 0.998× [0.992, 0.998] | 23,562 |
| Intervallo wall della telemetria | ms | 363,857 → 358,136 | 0.984× [0.898, 1.031] | 441,969 → 439,050 | 0.996× [0.910, 1.021] | 228,492 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,786 |
| Preparazione e interruzione del processo figlio | ms | 36,611 → 32,308 | 0.872× [0.864, 1.080] | 42,276 → 41,703 | 0.997× [0.972, 1.035] | 27,244 |
| Riapertura | ms | 15,305 → 14,134 | 0.924× [0.869, 0.938] | 16,305 → 15,260 | 0.933× [0.886, 1.000] | 0,588 |
| Preparazione | ms | 36,611 → 32,308 | 0.872× [0.864, 1.080] | 42,276 → 41,703 | 0.997× [0.972, 1.035] | 27,244 |
| Verifica dei risultati | µs | 273,750 → 285,833 | 1.044× [1.016, 1.053] | 338,959 → 359,167 | 1.060× [1.007, 1.133] | 180,625 |
| Durata totale del recupero nel processo padre | ms | 15,690 → 14,530 | 0.926× [0.873, 0.940] | 16,680 → 15,644 | 0.936× [0.889, 1.004] | 7,804 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 608 → 608 | 1.000× [1.000, 1.000] | 20 |
| Picco RSS | MiB | 6,984 → 6,984 | 1.000× [1.000, 1.002] | 7,188 → 7,219 | 1.004× [1.002, 1.007] | 6,688 |
| WAL prima della riapertura | KiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,391 → 0,391 | 1.000× [1.000, 1.000] | 0,237 → 0,237 | 1.000× [1.000, 1.000] | 3,200 |
| Potenza media attribuita | W | 0,0284 → 0,0304 | 1.061× [1.055, 1.153] | 0,0265 → 0,0284 | 1.069× [0.979, 1.134] | 0,1281 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 15 | 0.938× [0.882, 1.000] | 16 → 16 | 1.000× [0.882, 1.133] | 11 |
| CPU di sistema | µs | 556 → 568 | 0.984× [0.977, 1.076] | 566 → 585 | 1.039× [1.000, 1.044] | 778 |
| CPU totale | ms | 0,853 → 0,873 | 0.988× [0.981, 1.053] | 0,914 → 0,935 | 1.023× [1.022, 1.023] | 1,099 |
| CPU utente | µs | 301 → 301 | 1.010× [0.974, 1.013] | 348 → 349 | 0.997× [0.989, 1.058] | 325 |
| Occupazione CPU del processo | % | 5,32 → 6,39 | 1.059× [1.052, 1.207] | 5,47 → 6,01 | 1.093× [1.018, 1.151] | 14,08 |
| RSS corrente a fine telemetria | MiB | 6,984 → 6,984 | 1.000× [1.000, 1.002] | 7,188 → 7,219 | 1.004× [1.002, 1.007] | 6,672 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,002 |
| Byte scritti attribuiti dal sistema | KiB | 144 → 144 | 1.000× [1.000, 1.000] | 144 → 144 | 1.000× [1.000, 1.000] | 64 |
| Velocità di scrittura attribuita | MiB/s | 8,963 → 9,678 | 1.080× [1.064, 1.146] | 8,431 → 8,989 | 1.069× [0.996, 1.125] | 8,009 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 448,173 → 445,215 | 0.997× [0.977, 1.007] | 443,498 → 445,182 | 1.001× [0.983, 1.008] | 991,153 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 99 → 100 | 1.010× [1.010, 1.010] | 112 → 114 | 1.018× [1.009, 1.018] | 84 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,984 → 6,984 | 1.000× [1.000, 1.002] | 7,188 → 7,219 | 1.004× [1.002, 1.007] | 6,688 |
| Intervallo wall della telemetria | ms | 15,690 → 14,530 | 0.926× [0.873, 0.940] | 16,680 → 15,644 | 0.936× [0.889, 1.004] | 7,804 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 8,280 |
| Preparazione e interruzione del processo figlio | ms | 42,783 → 40,677 | 0.977× [0.889, 1.006] | 58,631 → 56,369 | 0.970× [0.936, 1.035] | 31,676 |
| Riapertura | ms | 14,097 → 13,704 | 0.972× [0.707, 1.001] | 15,625 → 14,578 | 0.892× [0.889, 1.002] | 0,563 |
| Preparazione | ms | 42,783 → 40,677 | 0.977× [0.889, 1.006] | 58,631 → 56,369 | 0.970× [0.936, 1.035] | 31,676 |
| Verifica dei risultati | ms | 1,691 → 1,696 | 1.003× [1.002, 1.012] | 1,988 → 2,010 | 1.009× [0.918, 1.031] | 1,611 |
| Durata totale del recupero nel processo padre | ms | 15,794 → 15,403 | 0.975× [0.741, 1.001] | 17,645 → 16,608 | 0.905× [0.894, 1.003] | 10,704 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2,016 → 2,016 | 1.000× [1.000, 1.000] | 0,121 |
| Picco RSS | MiB | 8,359 → 8,391 | 1.004× [1.000, 1.006] | 8,578 → 8,594 | 1.002× [1.002, 1.004] | 8,188 |
| WAL prima della riapertura | KiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,136 → 0,136 | 1.000× [1.000, 1.000] | 0,070 → 0,070 | 1.000× [1.000, 1.000] | 0,516 |
| Potenza media attribuita | W | 0,0285 → 0,0291 | 1.022× [1.004, 1.350] | 0,0265 → 0,0275 | 1.097× [1.006, 1.126] | 0,2702 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 15 → 15 | 1.000× [0.938, 1.067] | 16 → 15 | 0.941× [0.938, 1.000] | 11 |
| CPU di sistema | µs | 762 → 776 | 1.037× [1.008, 1.045] | 865 → 892 | 1.071× [0.818, 1.081] | 950 |
| CPU totale | ms | 2,247 → 2,264 | 1.008× [1.006, 1.020] | 2,570 → 2,587 | 1.012× [0.921, 1.039] | 2,498 |
| CPU utente | ms | 1,495 → 1,496 | 1.007× [0.990, 1.008] | 1,710 → 1,695 | 0.983× [0.977, 1.018] | 1,545 |
| Occupazione CPU del processo | % | 14,20 → 14,65 | 1.031× [1.007, 1.377] | 14,96 → 15,58 | 1.029× [1.009, 1.148] | 23,34 |
| RSS corrente a fine telemetria | MiB | 8,359 → 8,391 | 1.004× [1.000, 1.006] | 8,578 → 8,594 | 1.002× [1.002, 1.004] | 8,156 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,460 |
| Byte scritti attribuiti dal sistema | KiB | 144 → 144 | 1.000× [1.000, 1.000] | 144 → 144 | 1.000× [1.000, 1.000] | 64 |
| Velocità di scrittura attribuita | MiB/s | 8,904 → 9,130 | 1.025× [0.999, 1.349] | 7,970 → 8,467 | 1.105× [0.997, 1.118] | 5,839 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0,446 → 0,446 | 1.000× [0.996, 1.005] | 0,450 → 0,458 | 1.009× [0.981, 1.019] | 2,899 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 187 → 189 | 1.011× [1.000, 1.011] | 201 → 202 | 1.005× [1.005, 1.010] | 179 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,359 → 8,391 | 1.004× [1.000, 1.006] | 8,578 → 8,594 | 1.002× [1.002, 1.004] | 8,188 |
| Intervallo wall della telemetria | ms | 15,794 → 15,403 | 0.975× [0.741, 1.001] | 17,645 → 16,608 | 0.905× [0.894, 1.003] | 10,704 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,966 → 12,133 | 0.995× [0.864, 1.080] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.122,01 → 9.295,30 | 1.012× [0.995, 1.035] | 6.588,62 → 6.667,87 | 1.011× [1.006, 1.014] | 8.803,14 |
| JOIN e aggregazione · frequenza di servizio | op/s | 7.370,55 → 7.515,03 | 1.023× [1.007, 1.036] | 5.853,59 → 6.008,11 | 1.023× [1.018, 1.026] | 5.265,41 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.935,43 → 4.997,50 | 1.013× [0.994, 1.026] | 4.131,27 → 4.161,07 | 1.007× [0.988, 1.021] | 4.484,68 |
| Commit in preparazione | ms | 17,312 → 18,337 | 1.069× [0.941, 1.280] | 14,465 → 14,526 | 1.003× [0.934, 1.017] | 8,507 |
| Caricamento in preparazione | ms | 1,596 → 1,564 | 0.982× [0.965, 0.994] | 1,557 → 1,561 | 1.005× [0.993, 1.035] | 0,531 |
| Preparazione | ms | 38,099 → 40,092 | 1.061× [0.838, 1.084] | 50,099 → 48,823 | 0.975× [0.917, 0.995] | 25,882 |
| Apertura e schema in preparazione | ms | 21,056 → 20,251 | 0.960× [0.762, 1.059] | 21,027 → 18,742 | 0.930× [0.880, 0.988] | 16,915 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 23.218,66 → 23.107,98 | 1.003× [0.972, 1.003] | 15.261,87 → 15.160,60 | 0.991× [0.985, 0.998] | 48.401,89 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.731,37 → 12.012,32 | 1.029× [0.995, 1.033] | 8.970,97 → 8.928,06 | 1.002× [0.966, 1.004] | 10.490,20 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 104 → 102,208 | 0.991× [0.962, 1.009] | 144,812 → 143,312 | 0.989× [0.982, 0.990] | 111,500 |
| Scansione completa · P95 | µs | 108,167 → 109,417 | 1.000× [0.974, 1.037] | 156,375 → 152,375 | 1.005× [0.956, 1.016] | 117,542 |
| Scansione completa · minimo dei campioni | µs | 102,708 → 101,291 | 0.989× [0.961, 1.007] | 141,334 → 141,334 | 1.000× [0.978, 1.003] | 110,250 |
| Scansione completa · massimo dei campioni | µs | 213,625 → 205,583 | 0.959× [0.947, 0.967] | 265,542 → 265,500 | 1.005× [0.976, 1.031] | 146,584 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 125,875 → 125,187 | 0.979× [0.976, 1.012] | 161,250 → 156,479 | 0.972× [0.969, 0.980] | 186,624 |
| JOIN e aggregazione · P95 | µs | 141,708 → 141 | 1.002× [0.938, 1.068] | 174,792 → 173,583 | 0.977× [0.936, 1.008] | 195,417 |
| JOIN e aggregazione · minimo dei campioni | µs | 124,791 → 123,291 | 0.977× [0.968, 0.997] | 158,625 → 154,042 | 0.977× [0.965, 0.980] | 184,375 |
| JOIN e aggregazione · massimo dei campioni | µs | 264,041 → 238,417 | 0.924× [0.851, 0.966] | 322,833 → 312,875 | 0.995× [0.969, 1.043] | 221,167 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 196,771 → 194,979 | 0.991× [0.973, 0.995] | 237,270 → 235,896 | 0.994× [0.976, 1.013] | 221,562 |
| Ordinamento non indicizzato · P95 | µs | 214,375 → 216,834 | 0.996× [0.961, 1.067] | 261,583 → 258,792 | 0.982× [0.968, 1.024] | 227,791 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 194,875 → 192,042 | 0.985× [0.968, 1.006] | 233,958 → 232,666 | 0.994× [0.976, 1.006] | 216,708 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 249,500 → 249,833 | 0.997× [0.973, 1.007] | 298,166 → 292,708 | 0.990× [0.959, 1.021] | 251,959 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 38,230 → 40,562 | 1.058× [1.013, 1.062] | 59,521 → 59,062 | 0.993× [0.990, 1.006] | 18,500 |
| JOIN di tre tabelle · P95 | µs | 52,459 → 49,667 | 0.936× [0.896, 1.029] | 71,375 → 74,375 | 1.019× [0.983, 1.135] | 28,167 |
| JOIN di tre tabelle · minimo dei campioni | µs | 33,500 → 33,542 | 0.996× [0.989, 1.021] | 54,875 → 55,041 | 1.002× [0.992, 1.006] | 18,041 |
| JOIN di tre tabelle · massimo dei campioni | µs | 122,375 → 112,208 | 0.908× [0.873, 1.049] | 164,334 → 162,042 | 1.002× [0.952, 1.046] | 38,542 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 82,792 → 81,084 | 0.976× [0.970, 0.998] | 109,104 → 109,208 | 1.001× [0.980, 1.026] | 90,938 |
| Funzione finestra di rango · P95 | µs | 91,958 → 90,166 | 0.981× [0.923, 1.014] | 118,416 → 120,167 | 1.060× [0.975, 1.074] | 108,666 |
| Funzione finestra di rango · minimo dei campioni | µs | 81,750 → 80,458 | 0.973× [0.971, 0.996] | 107,833 → 108,417 | 0.998× [0.996, 1.024] | 89,416 |
| Funzione finestra di rango · massimo dei campioni | µs | 102,833 → 105,375 | 1.025× [0.968, 1.178] | 133,125 → 137,750 | 1.016× [1.013, 1.094] | 138,958 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,047 → 1,047 | 1.000× [1.000, 1.000] | 0,027 |
| File principale | MiB | 0,594 → 0,594 | 1.000× [1.000, 1.000] | 1,047 → 1,047 | 1.000× [1.000, 1.000] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1337 → 1,1279 | 0.995× [0.992, 1.014] | 0,8308 → 0,8417 | 0.999× [0.991, 1.017] | 0,9653 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,830 → 0,801 | 0.973× [0.947, 1.008] | 1,425 → 1,410 | 1.007× [0.989, 1.024] | 0,275 |
| CPU totale | ms | 12,768 → 12,589 | 0.985× [0.976, 0.999] | 16,065 → 15,875 | 0.994× [0.984, 0.997] | 14,085 |
| CPU utente | ms | 11,946 → 11,775 | 0.986× [0.974, 1.003] | 14,636 → 14,487 | 0.991× [0.984, 0.996] | 13,810 |
| Occupazione CPU del processo | % | 100,08 → 100,09 | 1.000× [1.000, 1.000] | 100,07 → 100,06 | 1.000× [1.000, 1.000] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,891 → 9,594 | 0.981× [0.968, 0.984] | 10,094 → 9,922 | 0.987× [0.983, 0.991] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,459 → 14,305 | 0.990× [0.980, 0.991] | 13,355 → 13,354 | 0.993× [0.988, 1.001] | 13,589 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 88 → 80 | 0.941× [0.909, 1.000] | 84 → 82 | 0.976× [0.943, 1.014] | 36 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,891 → 9,594 | 0.981× [0.968, 0.984] | 10,094 → 9,922 | 0.987× [0.983, 0.991] | 7,203 |
| Intervallo wall della telemetria | ms | 12,758 → 12,578 | 0.985× [0.976, 0.999] | 16,056 → 15,865 | 0.994× [0.984, 0.997] | 14,078 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 17,186 → 19,080 | 1.110× [1.099, 1.117] | 0 |
| Scansione completa · frequenza di servizio | op/s | 999,71 → 1.028,07 | 1.024× [1.022, 1.041] | 787,69 → 809,68 | 1.027× [0.999, 1.031] | 896,46 |
| JOIN e aggregazione · frequenza di servizio | op/s | 372,46 → 460,05 | 1.233× [1.231, 1.236] | 348,42 → 417,58 | 1.199× [1.128, 1.217] | 544,38 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 368,27 → 368,05 | 0.999× [0.993, 1.003] | 341,17 → 337,08 | 0.988× [0.988, 1.001] | 404,95 |
| Commit in preparazione | ms | 28,467 → 27,467 | 0.969× [0.833, 1.032] | 26,561 → 26,559 | 1.000× [0.964, 1.014] | 7,330 |
| Caricamento in preparazione | ms | 3,716 → 3,734 | 0.990× [0.976, 1.012] | 3,763 → 3,783 | 1.006× [0.954, 1.008] | 4,756 |
| Preparazione | ms | 51,387 → 51,754 | 1.007× [0.888, 1.038] | 70,570 → 68,377 | 0.993× [0.937, 1.015] | 28,178 |
| Apertura e schema in preparazione | ms | 20,084 → 20,426 | 1.051× [0.951, 1.071] | 21,269 → 19,754 | 0.929× [0.727, 0.950] | 16,945 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 16.545,98 → 16.434,12 | 0.972× [0.951, 1.000] | 12.428,00 → 11.562,77 | 0.930× [0.890, 1.000] | 41.352,43 |
| Funzione finestra di rango · frequenza di servizio | op/s | 11.047,83 → 11.171,25 | 1.011× [0.993, 1.027] | 8.517,43 → 8.496,32 | 0.982× [0.970, 1.013] | 9.807,44 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,963 → 0,937 | 0.977× [0.968, 0.984] | 1,234 → 1,199 | 0.971× [0.961, 0.992] | 1,082 |
| Scansione completa · minimo dei campioni | ms | 0,956 → 0,927 | 0.975× [0.961, 0.982] | 1,202 → 1,184 | 0.982× [0.969, 0.998] | 1,072 |
| Scansione completa · massimo dei campioni | ms | 1,218 → 1,216 | 0.958× [0.933, 1.008] | 1,515 → 1,506 | 1.011× [0.994, 1.030] | 1,331 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,661 → 2,153 | 0.807× [0.799, 0.809] | 2,848 → 2,377 | 0.835× [0.819, 0.897] | 1,838 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,612 → 2,116 | 0.814× [0.803, 0.815] | 2,816 → 2,357 | 0.837× [0.827, 0.891] | 1,812 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,782 → 2,344 | 0.847× [0.839, 0.880] | 2,980 → 2,551 | 0.856× [0.845, 0.873] | 1,865 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,707 → 2,711 | 1.007× [0.994, 1.013] | 2,907 → 2,962 | 1.019× [0.999, 1.019] | 2,453 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,634 → 2,647 | 1.005× [1.004, 1.015] | 2,840 → 2,885 | 1.016× [1.002, 1.028] | 2,415 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,810 → 2,765 | 0.981× [0.977, 0.999] | 3,110 → 3,083 | 0.987× [0.982, 1.008] | 2,619 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 51,417 → 53,271 | 1.090× [1.026, 1.104] | 69,833 → 74,604 | 1.068× [0.979, 1.122] | 20,771 |
| JOIN di tre tabelle · minimo dei campioni | µs | 43,625 → 43,208 | 0.977× [0.965, 1.013] | 63,209 → 66,666 | 1.055× [1.038, 1.062] | 16,667 |
| JOIN di tre tabelle · massimo dei campioni | µs | 113,708 → 111,500 | 0.985× [0.967, 1.065] | 150,542 → 170,917 | 1.099× [1.057, 1.151] | 43,542 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 89,458 → 88,958 | 0.990× [0.977, 0.998] | 115,666 → 114,750 | 1.009× [0.976, 1.027] | 96,708 |
| Funzione finestra di rango · minimo dei campioni | µs | 85,209 → 82,292 | 0.965× [0.939, 0.996] | 112,834 → 113,083 | 1.006× [0.994, 1.007] | 91,042 |
| Funzione finestra di rango · massimo dei campioni | µs | 101,041 → 100,250 | 1.003× [0.986, 1.022] | 125,583 → 133,459 | 1.063× [1.032, 1.081] | 136,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,250 → 1,250 | 1.000× [1.000, 1.000] | 2,438 → 2,438 | 1.000× [1.000, 1.000] | 0,129 |
| File principale | MiB | 1,250 → 1,250 | 1.000× [1.000, 1.000] | 2,438 → 2,438 | 1.000× [1.000, 1.000] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,600 → 1,475 | 0.922× [0.922, 0.922] | 0,821 → 0,756 | 0.922× [0.922, 0.922] | 0 |
| Potenza media attribuita | W | 1,4022 → 1,4103 | 1.006× [1.004, 1.009] | 1,3539 → 1,3625 | 1.007× [0.992, 1.009] | 1,1430 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 8 | 0.500× [0.500, 0.500] | 16 → 8 | 0.500× [0.471, 0.500] | 0 |
| CPU di sistema | ms | 11,135 → 7,944 | 0.713× [0.707, 0.714] | 12,004 → 8,834 | 0.736× [0.732, 0.763] | 0,486 |
| CPU totale | ms | 56,861 → 52,644 | 0.930× [0.923, 0.931] | 62,510 → 58,987 | 0.944× [0.934, 0.965] | 49,403 |
| CPU utente | ms | 45,550 → 44,736 | 0.984× [0.973, 0.985] | 50,690 → 50,113 | 0.995× [0.980, 1.011] | 48,917 |
| Occupazione CPU del processo | % | 98,79 → 99,04 | 1.003× [1.002, 1.003] | 98,91 → 99,16 | 1.003× [1.002, 1.003] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,891 → 11,734 | 0.988× [0.976, 0.995] | 12,188 → 11,984 | 0.990× [0.974, 0.990] | 9,328 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 1,844 | 0.922× [0.922, 0.922] | 2 → 1,844 | 0.922× [0.922, 0.922] | 0 |
| Velocità di scrittura attribuita | MiB/s | 34,754 → 34,687 | 0.994× [0.993, 1.002] | 31,635 → 30,993 | 0.980× [0.957, 0.990] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,387 → 74,741 | 0.932× [0.929, 0.933] | 86,095 → 81,065 | 0.949× [0.938, 0.956] | 56,122 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 137 → 141 | 1.044× [0.986, 1.068] | 134 → 137 | 1.030× [0.985, 1.062] | 165 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,891 → 11,734 | 0.988× [0.976, 0.995] | 12,188 → 11,984 | 0.990× [0.974, 0.990] | 9,328 |
| Intervallo wall della telemetria | ms | 57,548 → 53,154 | 0.928× [0.920, 0.929] | 63,222 → 59,488 | 0.941× [0.931, 0.964] | 49,394 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 70,875 → 70,994 | 0.991× [0.939, 1.015] | 0 |
| Scansione completa · frequenza di servizio | op/s | 95,11 → 95,78 | 1.004× [0.971, 1.017] | 75,18 → 77,06 | 1.028× [1.003, 1.058] | 89,42 |
| JOIN e aggregazione · frequenza di servizio | op/s | 49,41 → 56,13 | 1.126× [1.110, 1.175] | 43,60 → 49,71 | 1.140× [1.132, 1.188] | 42,49 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 43,47 → 44,20 | 1.013× [1.007, 1.019] | 39,48 → 40,03 | 1.005× [1.002, 1.023] | 29,63 |
| Commit in preparazione | ms | 63,706 → 52,794 | 0.829× [0.747, 0.873] | 64,761 → 50,693 | 0.783× [0.732, 0.805] | 13,916 |
| Caricamento in preparazione | ms | 21,569 → 21,877 | 1.002× [1.000, 1.015] | 21,666 → 21,683 | 1.012× [1.000, 1.024] | 48,971 |
| Preparazione | ms | 106,879 → 95,372 | 0.876× [0.869, 0.907] | 178,826 → 166,298 | 0.927× [0.906, 0.940] | 80,787 |
| Apertura e schema in preparazione | ms | 21,610 → 20,384 | 0.913× [0.892, 1.119] | 19,433 → 22,920 | 1.117× [0.992, 1.279] | 18,366 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 10.076,99 → 10.078,38 | 1.000× [0.868, 1.131] | 7.570,18 → 7.453,42 | 0.985× [0.890, 1.088] | 24.128,75 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.044,67 → 9.756,10 | 0.974× [0.961, 1.025] | 7.890,42 → 7.548,75 | 0.994× [0.943, 1.004] | 8.104,43 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 10,686 → 10,719 | 1.004× [0.988, 1.047] | 13,399 → 13,180 | 0.984× [0.923, 1.010] | 10,678 |
| Scansione completa · minimo dei campioni | ms | 9,648 → 9,440 | 0.983× [0.955, 1.000] | 12,315 → 12,061 | 0.979× [0.971, 0.980] | 10,445 |
| Scansione completa · massimo dei campioni | ms | 11,208 → 11,230 | 1.002× [0.985, 1.055] | 13,851 → 13,654 | 0.964× [0.937, 0.998] | 12,428 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,296 → 17,824 | 0.883× [0.844, 0.895] | 22,955 → 20,042 | 0.873× [0.845, 0.883] | 23,557 |
| JOIN e aggregazione · minimo dei campioni | ms | 20,109 → 17,591 | 0.890× [0.822, 0.905] | 22,894 → 19,684 | 0.865× [0.832, 0.870] | 23,453 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,309 → 18,082 | 0.890× [0.886, 0.902] | 22,961 → 20,505 | 0.893× [0.848, 0.899] | 23,633 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 23,081 → 22,875 | 0.992× [0.982, 1.000] | 25,522 → 25,155 | 0.992× [0.979, 0.997] | 33,462 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,251 → 21,879 | 0.983× [0.964, 0.996] | 24,519 → 24,130 | 0.993× [0.972, 0.997] | 33,443 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 23,778 → 23,335 | 0.991× [0.980, 0.997] | 25,823 → 25,709 | 0.996× [0.982, 1.005] | 33,907 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 82,417 → 80,709 | 0.992× [0.804, 1.103] | 111,625 → 118 | 1.140× [0.822, 1.221] | 39,375 |
| JOIN di tre tabelle · minimo dei campioni | µs | 69,750 → 80,042 | 1.023× [0.894, 1.230] | 97 → 95,583 | 1.033× [0.903, 1.125] | 35,833 |
| JOIN di tre tabelle · massimo dei campioni | µs | 136,875 → 143,250 | 0.991× [0.923, 1.141] | 192,375 → 191,250 | 0.994× [0.890, 1.115] | 49,042 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 97,750 → 98,792 | 1.016× [0.951, 1.034] | 125,875 → 131,292 | 1.001× [0.994, 1.055] | 119,250 |
| Funzione finestra di rango · minimo dei campioni | µs | 94,792 → 98,416 | 1.053× [0.960, 1.061] | 123,750 → 128,417 | 1.010× [0.990, 1.038] | 106,167 |
| Funzione finestra di rango · massimo dei campioni | µs | 104,625 → 106,083 | 1.015× [0.989, 1.054] | 132,334 → 137,083 | 1.006× [1.003, 1.088] | 143,459 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 16,781 → 16,781 | 1.000× [1.000, 1.000] | 1,199 |
| File principale | MiB | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 16,781 → 16,781 | 1.000× [1.000, 1.000] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,121 → 0,856 | 0.764× [0.764, 0.764] | 0,538 → 0,411 | 0.764× [0.764, 0.764] | 3,987 |
| Potenza media attribuita | W | 1,3908 → 1,3854 | 0.994× [0.970, 1.019] | 1,3357 → 1,3371 | 1.005× [0.999, 1.031] | 1,3883 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 9 | 0.750× [0.750, 0.750] | 12 → 9 | 0.750× [0.750, 0.750] | 7 |
| CPU di sistema | ms | 28,982 → 24,667 | 0.845× [0.789, 0.975] | 33,542 → 29,246 | 0.872× [0.741, 0.889] | 12,317 |
| CPU totale | ms | 189,339 → 181,400 | 0.965× [0.938, 0.980] | 213,114 → 204,336 | 0.962× [0.925, 0.967] | 232,532 |
| CPU utente | ms | 159,906 → 156,733 | 0.981× [0.965, 0.987] | 179,572 → 174,766 | 0.979× [0.959, 0.982] | 220,215 |
| Occupazione CPU del processo | % | 99,00 → 99,27 | 1.003× [1.002, 1.004] | 99,05 → 99,36 | 1.003× [1.003, 1.003] | 99,42 |
| RSS corrente a fine telemetria | MiB | 36,500 → 36,375 | 0.996× [0.995, 0.997] | 36,719 → 36,703 | 1.000× [0.997, 1.002] | 26,531 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 6,902 | 0.764× [0.764, 0.764] | 9,035 → 6,902 | 0.764× [0.764, 0.764] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 47,245 → 37,760 | 0.794× [0.782, 0.818] | 41,994 → 33,563 | 0.797× [0.793, 0.829] | 20,442 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 266,961 → 254,139 | 0.952× [0.948, 0.957] | 286,321 → 274,888 | 0.963× [0.950, 0.963] | 324,728 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 1.722 → 1.723 | 1.001× [0.999, 1.001] | 1.714 → 1.714 | 1.002× [0.995, 1.003] | 1.178 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 37,594 → 37,391 | 0.995× [0.994, 0.997] | 37,734 → 37,734 | 1.000× [0.998, 1.001] | 26,531 |
| Intervallo wall della telemetria | ms | 191,242 → 182,797 | 0.963× [0.934, 0.977] | 215,152 → 205,656 | 0.959× [0.922, 0.964] | 233,898 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 12,009 → 12,002 | 0.999× [0.934, 1.011] | 0 |
| Commit in preparazione | ms | 19,002 → 17,715 | 0.873× [0.819, 1.180] | 16,919 → 17,901 | 1.168× [1.058, 1.231] | 8,594 |
| Caricamento in preparazione | ms | 1,938 → 2,235 | 1.069× [0.887, 1.198] | 2,011 → 2,027 | 1.040× [0.990, 1.041] | 1,444 |
| Preparazione | ms | 35,667 → 33,761 | 0.901× [0.859, 1.056] | 42,722 → 45,027 | 1.033× [0.998, 1.101] | 20,036 |
| Apertura e schema in preparazione | ms | 14,660 → 12,816 | 0.912× [0.866, 0.943] | 13,481 → 13,136 | 0.953× [0.927, 1.105] | 9,965 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.581,87 → 9.530,39 | 1.010× [0.995, 1.010] | 9.225,76 → 9.564,31 | 1.054× [1.018, 1.063] | 16.657,76 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.451,96 → 5.380,86 | 1.007× [0.987, 1.013] | 5.199,02 → 5.466,83 | 1.048× [1.040, 1.066] | 8.451,00 |
| Chiave TEXT presente · frequenza di servizio | op/s | 56.698,54 → 56.814,18 | 1.002× [0.993, 1.032] | 55.110,20 → 56.798,27 | 1.034× [1.004, 1.073] | 161.551,15 |
| Chiave TEXT assente · frequenza di servizio | op/s | 307.064,01 → 290.104,81 | 0.985× [0.945, 1.018] | 260.216,76 → 294.118,51 | 1.182× [1.006, 1.205] | 223.003,23 |
| Intervallo TEXT · frequenza di servizio | op/s | 23.117,85 → 22.692,43 | 0.999× [0.982, 1.003] | 22.313,74 → 22.813,28 | 1.022× [1.022, 1.046] | 59.988,22 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 120,92 → 115,37 | 0.974× [0.943, 1.001] | 121,05 → 105,91 | 0.845× [0.700, 1.037] | 97,73 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 372,49 → 415,00 | 1.128× [1.057, 1.146] | 385,47 → 391,62 | 1.027× [0.853, 1.058] | 60.827,40 |
| UPDATE TEXT · frequenza di servizio | op/s | 91,41 → 90,77 | 0.993× [0.986, 1.023] | 92,12 → 81,89 | 0.847× [0.757, 1.042] | 97,56 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 103,188 → 101,750 | 0.988× [0.979, 0.990] | 103,542 → 102,084 | 0.989× [0.978, 0.990] | 58,688 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 105,916 → 118,416 | 1.118× [1.016, 1.120] | 123,750 → 119,750 | 0.932× [0.842, 0.990] | 70,208 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 111,625 → 125,833 | 1.032× [0.981, 1.127] | 145,791 → 123,625 | 0.848× [0.740, 1.137] | 77,625 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 102,583 → 100,833 | 0.987× [0.979, 0.988] | 102,583 → 101,333 | 0.987× [0.982, 0.991] | 53,792 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 125,667 → 134,209 | 0.989× [0.950, 1.068] | 161,875 → 138,083 | 0.844× [0.755, 1.070] | 81,166 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 181,500 → 179,062 | 0.989× [0.987, 0.992] | 182,062 → 177,854 | 0.970× [0.966, 1.002] | 113,208 |
| LIKE TEXT non indicizzato · P95 | µs | 189,542 → 216,791 | 1.155× [0.984, 1.156] | 218,875 → 212,875 | 0.961× [0.881, 0.975] | 140,833 |
| LIKE TEXT non indicizzato · P99 | µs | 200,666 → 226,125 | 1.001× [0.931, 1.127] | 275,791 → 228,375 | 0.806× [0.725, 0.952] | 159,667 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 178,750 → 177,125 | 0.987× [0.985, 1.001] | 180,375 → 175,708 | 0.968× [0.964, 1.006] | 109,792 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 284,708 → 311,083 | 1.093× [1.079, 1.108] | 305,834 → 275,833 | 0.866× [0.789, 1.035] | 179,167 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,834 → 15,875 | 1.003× [0.984, 1.005] | 15,854 → 15,833 | 1.008× [0.993, 1.009] | 5,750 |
| Chiave TEXT presente · P95 | µs | 16,709 → 19,084 | 1.129× [0.919, 1.142] | 22,208 → 19,208 | 0.865× [0.738, 1.029] | 7,459 |
| Chiave TEXT presente · P99 | µs | 29,083 → 27,042 | 0.940× [0.693, 0.968] | 29,125 → 26,583 | 0.913× [0.693, 0.980] | 9,666 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,541 → 15,500 | 0.997× [0.987, 1.003] | 15,458 → 15,459 | 1.000× [0.995, 1.011] | 5,458 |
| Chiave TEXT presente · massimo dei campioni | µs | 150,417 → 139,458 | 0.927× [0.884, 0.985] | 158,792 → 141,750 | 0.969× [0.665, 1.070] | 25,541 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,458 → 1,375 | 0.943× [0.917, 1.059] | 1,458 → 1,416 | 0.971× [0.917, 0.972] | 4,250 |
| Chiave TEXT assente · P95 | µs | 1,625 → 1,708 | 1.026× [0.880, 1.051] | 1,875 → 1,708 | 0.844× [0.745, 0.954] | 5,292 |
| Chiave TEXT assente · P99 | µs | 5,084 → 3,125 | 0.573× [0.500, 2.791] | 3,459 → 2,750 | 0.943× [0.452, 0.976] | 8,666 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,292 → 1,291 | 0.999× [0.968, 1.033] | 1,333 → 1,291 | 0.968× [0.968, 1.000] | 4,125 |
| Chiave TEXT assente · massimo dei campioni | µs | 177,041 → 195,750 | 1.015× [1.013, 1.106] | 231,625 → 196,292 | 0.813× [0.766, 1.021] | 9,333 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40,104 → 40 | 0.997× [0.990, 1.006] | 40,625 → 39,916 | 0.990× [0.870, 0.997] | 15,896 |
| Intervallo TEXT · P95 | µs | 50,875 → 58,292 | 1.003× [0.999, 1.146] | 59,583 → 58 | 0.980× [0.845, 1.066] | 19,917 |
| Intervallo TEXT · P99 | µs | 56,834 → 59,875 | 0.975× [0.973, 1.054] | 66,542 → 59,208 | 0.828× [0.773, 0.973] | 25,167 |
| Intervallo TEXT · minimo dei campioni | µs | 39 → 38,959 | 1.004× [0.984, 1.009] | 38,833 → 38,833 | 1.000× [0.985, 1.001] | 15,125 |
| Intervallo TEXT · massimo dei campioni | µs | 63,750 → 75,458 | 0.938× [0.928, 1.196] | 79 → 66,167 | 0.874× [0.775, 0.899] | 29,500 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 10,889 → 10,858 | 0.997× [0.961, 0.998] | 10,631 → 11,996 | 1.209× [0.975, 1.287] | 10,984 |
| UPDATE TEXT · P95 | ms | 14,737 → 14,926 | 1.013× [0.897, 1.041] | 14,027 → 16,761 | 1.200× [0.927, 1.202] | 11,936 |
| UPDATE TEXT · P99 | ms | 16,218 → 16,935 | 1.007× [0.933, 1.102] | 14,921 → 18,500 | 1.250× [1.116, 1.275] | 12,164 |
| UPDATE TEXT · minimo dei campioni | ms | 7,234 → 7,009 | 0.986× [0.969, 1.075] | 6,765 → 7,128 | 1.085× [0.977, 1.682] | 3,680 |
| UPDATE TEXT · massimo dei campioni | ms | 18,898 → 17,768 | 0.946× [0.787, 1.010] | 14,923 → 20,625 | 1.382× [1.189, 1.409] | 14,809 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 8,149 → 8,117 | 1.017× [0.984, 1.049] | 7,682 → 9,430 | 1.267× [1.012, 1.472] | 10,965 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 12,439 → 12,488 | 1.010× [1.004, 1.021] | 12,381 → 12,917 | 1.037× [0.973, 1.074] | 11,917 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 13,345 → 13,089 | 0.978× [0.960, 1.052] | 12,754 → 13,168 | 1.061× [1.005, 1.120] | 12,157 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 4,488 → 4,539 | 0.981× [0.974, 1.014] | 4,484 → 4,720 | 1.053× [1.023, 2.143] | 3,667 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 16,052 → 14,540 | 0.935× [0.721, 1.052] | 12,861 → 17,705 | 1.375× [1.359, 1.502] | 14,778 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,721 → 2,368 | 0.892× [0.861, 0.925] | 2,640 → 2,587 | 0.938× [0.900, 1.083] | 0,018 |
| UPDATE TEXT, esecuzione · P95 | ms | 3,573 → 3,531 | 0.897× [0.815, 0.990] | 3,493 → 4,460 | 1.255× [0.997, 1.477] | 0,024 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,829 → 4,884 | 1.121× [0.883, 1.154] | 4,640 → 4,988 | 1.075× [0.891, 1.672] | 0,035 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,467 → 1,488 | 1.001× [1.001, 1.014] | 1,474 → 1,470 | 0.990× [0.973, 0.997] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,586 → 5,360 | 0.960× [0.864, 1.142] | 4,963 → 5,381 | 1.084× [0.906, 1.815] | 0,051 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 11,578 → 11,547 | 1.000× [0.972, 1.000] | 11,969 → 12,188 | 1.001× [0.984, 1.018] | 0,207 |
| File principale | MiB | 11,406 → 11,406 | 1.000× [1.000, 1.000] | 11,719 → 11,719 | 1.000× [1.000, 1.000] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,740 → 2,740 | 1.000× [1.000, 1.002] | 2,706 → 2,706 | 1.000× [1.000, 1.000] | 14,057 |
| Potenza media attribuita | W | 0,1471 → 0,1549 | 1.122× [1.033, 1.220] | 0,1562 → 0,1425 | 0.917× [0.776, 1.020] | 0,0398 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.530 → 1.554 | 1.001× [0.996, 1.017] | 1.521 → 1.561 | 1.013× [1.000, 1.026] | 1.259 |
| CPU di sistema | ms | 206,441 → 179,359 | 0.905× [0.854, 0.970] | 201,695 → 202,262 | 0.987× [0.934, 1.279] | 55,248 |
| CPU totale | ms | 405,274 → 368,914 | 0.910× [0.886, 0.959] | 398,443 → 391,691 | 0.963× [0.955, 1.176] | 87,180 |
| CPU utente | ms | 198,038 → 187,793 | 0.921× [0.915, 0.948] | 196,748 → 195,216 | 0.992× [0.923, 1.072] | 31,932 |
| Occupazione CPU del processo | % | 35,26 → 31,29 | 0.931× [0.875, 0.954] | 34,91 → 33,90 | 0.995× [0.739, 1.001] | 7,95 |
| RSS corrente a fine telemetria | MiB | 10,250 → 10,297 | 1.008× [1.002, 1.025] | 10,359 → 10,391 | 1.003× [0.997, 1.005] | 7,734 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 31,250 → 31,250 | 1.000× [1.000, 1.002] | 31,707 → 31,707 | 1.000× [1.000, 1.000] | 2,910 |
| Velocità di scrittura attribuita | MiB/s | 27,198 → 27,088 | 0.996× [0.987, 1.023] | 27,782 → 24,850 | 0.852× [0.768, 1.042] | 2,759 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 172,096 → 206,897 | 1.097× [1.038, 1.236] | 179,894 → 178,615 | 0.978× [0.912, 1.194] | 41,940 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 101 → 107 | 1.059× [1.039, 1.434] | 103 → 114 | 1.107× [1.106, 1.122] | 37 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,250 → 10,297 | 1.008× [1.002, 1.025] | 10,359 → 10,391 | 1.003× [0.997, 1.005] | 7,734 |
| Intervallo wall della telemetria | s | 1,147 → 1,154 | 1.006× [0.978, 1.013] | 1,141 → 1,276 | 1.174× [0.960, 1.302] | 1,055 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,369 → 10,319 | 1.004× [0.839, 1.044] | 0 |
| Commit in preparazione | ms | 30,458 → 32,568 | 1.122× [0.913, 1.131] | 30,516 → 32,220 | 1.031× [0.911, 1.169] | 16,636 |
| Caricamento in preparazione | ms | 12,628 → 12,083 | 0.957× [0.861, 1.005] | 12,130 → 12,065 | 0.986× [0.976, 1.032] | 11,280 |
| Preparazione | ms | 56,530 → 58,991 | 1.059× [0.926, 1.074] | 67,889 → 67,664 | 0.997× [0.954, 1.090] | 38,782 |
| Apertura e schema in preparazione | ms | 14,009 → 14,184 | 1.018× [1.012, 1.021] | 13,202 → 13,724 | 1.010× [0.986, 1.063] | 10,274 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.055,85 → 1.072,57 | 1.017× [1.016, 1.019] | 1.059,01 → 1.068,42 | 1.009× [1.004, 1.029] | 1.979,19 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 563,33 → 588,77 | 1.034× [1.028, 1.045] | 578,74 → 591,87 | 1.030× [0.994, 1.046] | 1.017,43 |
| Chiave TEXT presente · frequenza di servizio | op/s | 32.762,23 → 32.935,20 | 1.005× [0.983, 1.020] | 33.955,74 → 33.491,41 | 0.977× [0.970, 1.076] | 114.613,18 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.100,53 → 15.138,13 | 1.002× [0.977, 1.035] | 14.799,74 → 14.789,28 | 0.999× [0.898, 1.011] | 208.246,56 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.197,53 → 21.981,07 | 0.996× [0.990, 0.997] | 22.366,14 → 22.205,77 | 0.997× [0.979, 1.005] | 53.637,42 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 74,14 → 75,74 | 1.010× [0.984, 1.022] | 75,65 → 74,00 | 1.001× [0.933, 1.008] | 87,09 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 91,36 → 91,34 | 0.992× [0.991, 1.006] | 92,23 → 92,70 | 0.996× [0.990, 1.005] | 118.723,25 |
| UPDATE TEXT · frequenza di servizio | op/s | 41,08 → 41,40 | 1.008× [0.988, 1.008] | 41,85 → 41,15 | 0.996× [0.965, 1.003] | 87,02 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 945,480 → 929,375 | 0.983× [0.981, 0.983] | 942,562 → 933,188 | 0.991× [0.970, 0.994] | 506,688 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 961,875 → 942,667 | 0.983× [0.980, 0.989] | 957,542 → 946,042 | 0.985× [0.965, 1.005] | 527,459 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 939 → 923,083 | 0.982× [0.982, 0.983] | 937,500 → 927,958 | 0.991× [0.975, 0.997] | 451,084 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 972,208 → 962,083 | 0.989× [0.989, 0.990] | 960,667 → 986,958 | 1.014× [0.974, 1.038] | 619,916 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,770 → 1,686 | 0.967× [0.953, 0.972] | 1,723 → 1,677 | 0.968× [0.957, 1.005] | 0,974 |
| LIKE TEXT non indicizzato · P95 | ms | 1,793 → 1,757 | 0.986× [0.980, 0.989] | 1,741 → 1,734 | 0.978× [0.959, 1.017] | 1,008 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,753 → 1,676 | 0.960× [0.956, 0.976] | 1,709 → 1,662 | 0.972× [0.957, 1.003] | 0,956 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,919 → 1,860 | 0.968× [0.966, 0.969] | 1,833 → 1,861 | 0.996× [0.988, 1.035] | 1,111 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,625 → 25,083 | 1.021× [1.003, 1.027] | 24,438 → 24,667 | 1.022× [1.009, 1.052] | 7,270 |
| Chiave TEXT presente · P95 | µs | 31 → 31,916 | 1.035× [0.987, 1.054] | 31,041 → 30,833 | 0.951× [0.950, 1.095] | 10,709 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,583 → 16,333 | 0.985× [0.975, 1.000] | 16,166 → 16,500 | 1.021× [0.992, 1.026] | 6,584 |
| Chiave TEXT presente · massimo dei campioni | µs | 144,750 → 134,958 | 0.921× [0.909, 0.989] | 131,958 → 128,708 | 0.950× [0.718, 1.089] | 27,417 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,646 → 1,646 | 0.988× [0.975, 1.039] | 1,625 → 1,625 | 1.000× [0.929, 1.026] | 4,604 |
| Chiave TEXT assente · P95 | µs | 8,291 → 8,042 | 0.951× [0.884, 1.021] | 7,500 → 8 | 1.060× [1.056, 1.116] | 5,666 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,500 | 1.000× [0.946, 1.027] | 1,541 → 1,500 | 0.973× [0.948, 1.057] | 4,375 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,285 → 1,281 | 0.997× [0.965, 1.027] | 1,314 → 1,314 | 1.000× [0.990, 1.117] | 0,009 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 42,375 → 42,583 | 1.005× [0.995, 1.011] | 41,771 → 42,021 | 1.008× [0.990, 1.014] | 17,792 |
| Intervallo TEXT · P95 | µs | 59,875 → 59,542 | 0.992× [0.984, 1.008] | 59,125 → 59,959 | 1.019× [1.007, 1.049] | 20,042 |
| Intervallo TEXT · minimo dei campioni | µs | 27,458 → 27,417 | 1.005× [0.991, 1.011] | 27,416 → 27,833 | 1.026× [0.969, 1.035] | 16,500 |
| Intervallo TEXT · massimo dei campioni | µs | 70,083 → 74,791 | 1.066× [0.992, 1.071] | 68,250 → 71,333 | 1.045× [0.989, 1.072] | 32,667 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 24,279 → 23,962 | 0.981× [0.966, 1.021] | 23,463 → 23,940 | 1.020× [1.019, 1.041] | 11,954 |
| UPDATE TEXT · P95 | ms | 25,061 → 24,944 | 0.999× [0.995, 1.001] | 24,945 → 24,974 | 1.001× [1.000, 1.040] | 12,090 |
| UPDATE TEXT · minimo dei campioni | ms | 22,838 → 22,024 | 0.964× [0.892, 0.998] | 21,863 → 20,197 | 0.877× [0.870, 1.191] | 10,028 |
| UPDATE TEXT · massimo dei campioni | ms | 25,946 → 25,882 | 1.037× [0.962, 1.144] | 34,840 → 34,784 | 1.019× [0.941, 1.112] | 12,620 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 13,237 → 13,206 | 0.976× [0.952, 1.028] | 12,821 → 13,170 | 1.036× [1.019, 1.085] | 11,947 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 14,318 → 14,101 | 1.008× [0.985, 1.011] | 14,120 → 14,246 | 0.998× [0.982, 1.070] | 12,083 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 11,833 → 11,373 | 0.961× [0.830, 0.973] | 10,952 → 9,161 | 0.771× [0.752, 1.513] | 10,017 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 15,210 → 15,120 | 1.074× [0.928, 1.246] | 24,126 → 24,254 | 1.015× [0.923, 1.171] | 12,608 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,996 → 10,953 | 1.007× [0.987, 1.011] | 10,857 → 10,794 | 1.002× [0.993, 1.004] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 11,298 → 11,211 | 0.989× [0.985, 1.002] | 11,052 → 10,990 | 1.007× [0.982, 1.009] | 0,013 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,560 → 10,568 | 1.001× [0.982, 1.023] | 10,512 → 10,531 | 1.009× [1.002, 1.020] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,317 → 11,247 | 0.995× [0.985, 0.997] | 11,067 → 11,104 | 1.009× [0.988, 1.017] | 0,019 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,812 → 4,812 | 1.000× [1.000, 1.000] | 7,266 → 7,266 | 1.000× [1.000, 1.000] | 1,926 |
| File principale | MiB | 4,812 → 4,812 | 1.000× [1.000, 1.000] | 7,266 → 7,266 | 1.000× [1.000, 1.000] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,062 → 8,062 | 1.000× [1.000, 1.000] | 6,014 → 6,014 | 1.000× [1.000, 1.000] | 0,284 |
| Potenza media attribuita | W | 0,6839 → 0,6864 | 1.000× [0.977, 1.005] | 0,7154 → 0,7026 | 0.995× [0.958, 0.996] | 0,2117 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 382 → 384 | 0.997× [0.971, 1.035] | 390 → 381 | 0.995× [0.962, 1.003] | 243 |
| CPU di sistema | ms | 65,069 → 65,431 | 1.004× [0.998, 1.033] | 67,294 → 67,738 | 1.020× [1.001, 1.035] | 6,318 |
| CPU totale | ms | 303,508 → 302,347 | 0.999× [0.993, 0.999] | 312,236 → 309,658 | 1.005× [0.990, 1.005] | 53,772 |
| CPU utente | ms | 237,628 → 237,385 | 0.990× [0.989, 0.999] | 244,871 → 241,920 | 0.997× [0.982, 1.006] | 47,454 |
| Occupazione CPU del processo | % | 54,28 → 54,57 | 1.001× [0.991, 1.009] | 56,05 → 55,62 | 1.004× [0.964, 1.006] | 19,35 |
| RSS corrente a fine telemetria | MiB | 18,438 → 18,453 | 1.000× [0.997, 1.001] | 18,750 → 18,641 | 0.993× [0.993, 1.008] | 12,875 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,797 → 38,797 | 1.000× [1.000, 1.000] | 43,695 → 43,695 | 1.000× [1.000, 1.000] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 69,312 → 70,030 | 1.009× [0.992, 1.010] | 79,515 → 78,519 | 0.998× [0.974, 1.001] | 1,968 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 383,906 → 380,276 | 0.992× [0.984, 0.995] | 396,315 → 392,368 | 0.994× [0.983, 0.998] | 58,821 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 230 → 240 | 1.043× [1.013, 1.066] | 243 → 249 | 1.016× [1.016, 1.045] | 229 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,438 → 18,453 | 1.000× [0.997, 1.001] | 18,750 → 18,641 | 0.993× [0.993, 1.008] | 12,875 |
| Intervallo wall della telemetria | ms | 559,743 → 554,007 | 0.991× [0.990, 1.008] | 549,525 → 556,497 | 1.002× [0.999, 1.027] | 277,848 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 104,836 → 108,640 | 1.036× [1.036, 1.036] | 102,083 → 102,397 | 1.003× [1.003, 1.003] | 76,516 |
| Consolidamento | ms | 0 → 0 | — | 11,448 → 12,323 | 1.076× [1.076, 1.076] | 0 |
| Caricamento SQL | ms | 28,781 → 28,933 | 1.005× [1.005, 1.005] | 28,458 → 28,383 | 0.997× [0.997, 0.997] | 102,115 |
| Durata totale del caricamento | ms | 148,163 → 153,161 | 1.034× [1.034, 1.034] | 156,049 → 157,192 | 1.007× [1.007, 1.007] | 189,071 |
| Lettura del payload logico | GiB/s | 2,377 → 2,384 | 1.003× [1.003, 1.003] | 2,465 → 2,458 | 0.997× [0.997, 0.997] | 2,384 |
| Lettura logica con aperture e verifica | GiB/s | 1,916 → 1,931 | 1.008× [1.008, 1.008] | 1,986 → 1,978 | 0.996× [0.996, 0.996] | 1,866 |
| Scansione e materializzazione | ms | 13,145 → 13,107 | 0.997× [0.997, 0.997] | 12,678 → 12,713 | 1.003× [1.003, 1.003] | 13,110 |
| Aperture durante scansione | µs | 326,042 → 321,750 | 0.987× [0.987, 0.987] | 287,708 → 297,291 | 1.033× [1.033, 1.033] | 588,083 |
| Durata totale della scansione | ms | 16,311 → 16,180 | 0.992× [0.992, 0.992] | 15,732 → 15,802 | 1.004× [1.004, 1.004] | 16,748 |
| Preparazione | ms | 14,449 → 15,490 | 1.072× [1.072, 1.072] | 13,997 → 14,024 | 1.002× [1.002, 1.002] | 9,928 |
| Verifica dei risultati | ms | 2,758 → 2,670 | 0.968× [0.968, 0.968] | 2,682 → 2,707 | 1.009× [1.009, 1.009] | 2,594 |
| Durata totale del carico | ms | 164,474 → 169,342 | 1.030× [1.030, 1.030] | 171,780 → 172,994 | 1.007× [1.007, 1.007] | 205,820 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,281 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,281 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,873 → 3,873 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5516 → 0,5356 | 0.971× [0.971, 0.971] | 0,5252 → 0,5215 | 0.993× [0.993, 0.993] | 1,1339 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 49 → 48 | 0.980× [0.980, 0.980] | 69 → 62 | 0.899× [0.899, 0.899] | 30 |
| CPU totale per riga logica del carico | ns/riga | 472.277,34 → 469.746,09 | 0.995× [0.995, 0.995] | 465.320,31 → 464.519,53 | 0.998× [0.998, 0.998] | 712.027,34 |
| CPU di sistema | ms | 77,998 → 77,590 | 0.995× [0.995, 0.995] | 76,098 → 75,752 | 0.995× [0.995, 0.995] | 158,810 |
| CPU totale | ms | 120,903 → 120,255 | 0.995× [0.995, 0.995] | 119,122 → 118,917 | 0.998× [0.998, 0.998] | 182,279 |
| CPU utente | ms | 42,905 → 42,665 | 0.994× [0.994, 0.994] | 43,024 → 43,165 | 1.003× [1.003, 1.003] | 23,469 |
| Occupazione CPU del processo | % | 73,51 → 71,01 | 0.966× [0.966, 0.966] | 69,35 → 68,74 | 0.991× [0.991, 0.991] | 88,56 |
| RSS corrente a fine telemetria | MiB | 55,547 → 55,672 | 1.002× [1.002, 1.002] | 55,609 → 55,766 | 1.003× [1.003, 1.003] | 45,281 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,523 → 140,523 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 853,812 → 829,269 | 0.971× [0.971, 0.971] | 818,042 → 812,302 | 0.993× [0.993, 0.993] | 316,455 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,903 → 2,902 | 1.000× [1.000, 1.000] | 2,887 → 2,887 | 1.000× [1.000, 1.000] | 7,468 |
| Energia attribuita | mJ | 90,724 → 90,693 | 1.000× [1.000, 1.000] | 90,220 → 90,211 | 1.000× [1.000, 1.000] | 233,388 |
| Energia attribuita per riga logica del carico | nJ/riga | 354.390,26 → 354.269,43 | 1.000× [1.000, 1.000] | 352.423,48 → 352.385,59 | 1.000× [1.000, 1.000] | 911.671,67 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.211 → 3.218 | 1.002× [1.002, 1.002] | 3.215 → 3.224 | 1.003× [1.003, 1.003] | 2.564 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 55,547 → 55,672 | 1.002× [1.002, 1.002] | 55,609 → 55,766 | 1.003× [1.003, 1.003] | 45,297 |
| Intervallo wall della telemetria | ms | 164,474 → 169,342 | 1.030× [1.030, 1.030] | 171,780 → 172,994 | 1.007× [1.007, 1.007] | 205,820 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 5,263 → 3,288 | 0.625× [0.625, 0.625] | 3,658 → 3,494 | 0.955× [0.955, 0.955] | 3,054 |
| Consolidamento | ms | 0 → 0 | — | 370,180 → 372,119 | 1.005× [1.005, 1.005] | 0 |
| Caricamento SQL | s | 0,902 → 0,898 | 0.995× [0.995, 0.995] | 0,902 → 0,901 | 0.999× [0.999, 0.999] | 3,293 |
| Durata totale del caricamento | s | 6,615 → 4,590 | 0.694× [0.694, 0.694] | 5,344 → 5,167 | 0.967× [0.967, 0.967] | 6,685 |
| Lettura del payload logico | GiB/s | 3,182 → 3,164 | 0.994× [0.994, 0.994] | 3,286 → 3,412 | 1.038× [1.038, 1.038] | 3,199 |
| Lettura logica con aperture e verifica | GiB/s | 2,439 → 2,426 | 0.995× [0.995, 0.995] | 2,506 → 2,605 | 1.040× [1.040, 1.040] | 2,337 |
| Scansione e materializzazione | ms | 314,248 → 316,078 | 1.006× [1.006, 1.006] | 304,319 → 293,114 | 0.963× [0.963, 0.963] | 312,567 |
| Aperture durante scansione | ms | 9,109 → 9,172 | 1.007× [1.007, 1.007] | 8,930 → 8,688 | 0.973× [0.973, 0.973] | 17,696 |
| Durata totale della scansione | ms | 410,078 → 412,283 | 1.005× [1.005, 1.005] | 399,063 → 383,896 | 0.962× [0.962, 0.962] | 427,907 |
| Preparazione | ms | 446,731 → 400,744 | 0.897× [0.897, 0.897] | 411,903 → 398,544 | 0.968× [0.968, 0.968] | 321,520 |
| Verifica dei risultati | ms | 84,144 → 84,430 | 1.003× [1.003, 1.003] | 83,354 → 79,962 | 0.959× [0.959, 0.959] | 84,419 |
| Durata totale del carico | s | 7,025 → 5,002 | 0.712× [0.712, 0.712] | 5,743 → 5,551 | 0.967× [0.967, 0.967] | 7,113 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,134 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,870 → 3,873 | 1.001× [1.001, 1.001] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Potenza media attribuita | W | 0,3918 → 0,5502 | 1.404× [1.404, 1.404] | 0,4799 → 0,4951 | 1.032× [1.032, 1.032] | 1,0162 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.670 → 1.638 | 0.981× [0.981, 0.981] | 2.043 → 2.147 | 1.051× [1.051, 1.051] | 1.021 |
| CPU totale per riga logica del carico | ns/riga | 434.560,79 → 435.180,05 | 1.001× [1.001, 1.001] | 437.977,66 → 430.282,10 | 0.982× [0.982, 0.982] | 705.426,64 |
| CPU di sistema | s | 2,221 → 2,231 | 1.004× [1.004, 1.004] | 2,252 → 2,193 | 0.974× [0.974, 0.974] | 5,054 |
| CPU totale | s | 3,560 → 3,565 | 1.001× [1.001, 1.001] | 3,588 → 3,525 | 0.982× [0.982, 0.982] | 5,779 |
| CPU utente | s | 1,339 → 1,334 | 0.996× [0.996, 0.996] | 1,336 → 1,332 | 0.997× [0.997, 0.997] | 0,724 |
| Occupazione CPU del processo | % | 50,68 → 71,27 | 1.406× [1.406, 1.406] | 62,47 → 63,50 | 1.016× [1.016, 1.016] | 81,25 |
| RSS corrente a fine telemetria | MiB | 57,203 → 56,578 | 0.989× [0.989, 0.989] | 56,500 → 60,234 | 1.066× [1.066, 1.066] | 45,734 |
| Byte letti attribuiti dal sistema | KiB | 184 → 0 | 0.000× [0.000, 0.000] | 76 → 0 | 0.000× [0.000, 0.000] | 228 |
| Velocità di lettura attribuita | KiB/s | 26,193 → 0 | 0.000× [0.000, 0.000] | 13,233 → 0 | 0.000× [0.000, 0.000] | 32,055 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,387 → 4,391 | 1.001× [1.001, 1.001] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 639,704 → 898,416 | 1.404× [1.404, 1.404] | 782,276 → 810,069 | 1.036× [1.036, 1.036] | 293,032 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,752 → 2,752 | 1.000× [1.000, 1.000] | 2,756 → 2,748 | 0.997× [0.997, 0.997] | 7,228 |
| Energia attribuita | J | 2,752 → 2,752 | 1.000× [1.000, 1.000] | 2,756 → 2,748 | 0.997× [0.997, 0.997] | 7,228 |
| Energia attribuita per riga logica del carico | nJ/riga | 335.950,35 → 335.948,66 | 1.000× [1.000, 1.000] | 336.438,39 → 335.498,68 | 0.997× [0.997, 0.997] | 882.318,57 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.317 → 3.276 | 0.988× [0.988, 0.988] | 3.272 → 3.510 | 1.073× [1.073, 1.073] | 2.872 |
| Page-in | unità | 1 → 2 | 2.000× [2.000, 2.000] | 1 → 2 | 2.000× [2.000, 2.000] | 8 |
| Picco RSS del processo a fine telemetria | MiB | 57,203 → 56,578 | 0.989× [0.989, 0.989] | 56,500 → 60,234 | 1.066× [1.066, 1.066] | 45,750 |
| Intervallo wall della telemetria | s | 7,025 → 5,002 | 0.712× [0.712, 0.712] | 5,743 → 5,551 | 0.967× [0.967, 0.967] | 7,113 |

## Bulk staged-owner release and automatic large COW

Matched single-writer transactions on 30 nonnullable integer columns. Each source and option
has three fresh-process observations at each of 10,000, 100,000, 400,000 and 1,000,000 rows.
All cells are checked after the explicit checkpoint and reopen. The external reference uses
its existing matched durable WAL setup. The prior and candidate default, and both explicit COW
options, are measured in matched pairs. The candidate forced-ordinary control disables automatic COW.
Times and memory are medians, with acknowledgement and checkpoint shown independently.
The complete durable interval includes both operations and their intervening extent check.
RSS is the process high-water mark at the end of the timed interval, including setup; verification
and reopen occur afterward. Requested retirement remains part of the complete durable cost.

| Rows | Arm | Load (ms) | Acknowledgement (ms) | Checkpoint (ms) | Durable (ms) | Total (ms) | Reopen (ms) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 33.109 | 23.512 | 0.000 | 23.518 | 54.711 | 0.213 |
| 10,000 | candidate-default | 31.406 | 19.458 | 0.001 | 19.464 | 53.643 | 0.212 |
| 10,000 | candidate-ordinary | 32.341 | 20.651 | 0.000 | 20.660 | 52.727 | 0.211 |
| 10,000 | prior-cow | 32.887 | 21.595 | 0.000 | 21.599 | 54.495 | 0.220 |
| 10,000 | candidate-cow | 31.886 | 19.421 | 0.000 | 19.426 | 49.733 | 0.201 |
| 10,000 | reference | 30.040 | 11.125 | 5.091 | 15.794 | 45.889 | 0.492 |
| 100,000 | prior-default | 302.496 | 77.776 | 0.001 | 77.789 | 380.781 | 0.250 |
| 100,000 | candidate-default | 298.519 | 68.433 | 0.001 | 68.462 | 366.586 | 0.279 |
| 100,000 | candidate-ordinary | 288.992 | 69.942 | 0.001 | 69.970 | 357.967 | 0.294 |
| 100,000 | prior-cow | 287.005 | 79.062 | 0.001 | 79.076 | 364.373 | 0.282 |
| 100,000 | candidate-cow | 287.892 | 56.584 | 0.001 | 56.607 | 349.036 | 0.280 |
| 100,000 | reference | 332.959 | 9.658 | 26.073 | 35.397 | 368.372 | 0.570 |
| 400,000 | prior-default | 1,158.041 | 229.882 | 0.001 | 229.912 | 1,386.632 | 0.313 |
| 400,000 | candidate-default | 1,162.862 | 181.165 | 0.001 | 181.186 | 1,344.075 | 0.300 |
| 400,000 | candidate-ordinary | 1,141.578 | 213.817 | 0.001 | 213.848 | 1,358.873 | 0.322 |
| 400,000 | prior-cow | 1,152.822 | 254.888 | 0.001 | 254.919 | 1,410.382 | 0.293 |
| 400,000 | candidate-cow | 1,160.239 | 178.372 | 0.001 | 178.401 | 1,334.759 | 0.300 |
| 400,000 | reference | 1,334.437 | 10.971 | 63.628 | 73.444 | 1,406.543 | 0.659 |
| 1,000,000 | prior-default | 2,886.010 | 574.274 | 0.001 | 574.307 | 3,460.348 | 0.303 |
| 1,000,000 | candidate-default | 2,826.408 | 415.830 | 0.001 | 415.855 | 3,242.947 | 0.310 |
| 1,000,000 | candidate-ordinary | 2,813.445 | 487.011 | 0.002 | 487.043 | 3,275.993 | 0.303 |
| 1,000,000 | prior-cow | 2,874.086 | 574.318 | 0.001 | 574.353 | 3,458.818 | 0.309 |
| 1,000,000 | candidate-cow | 2,853.540 | 384.315 | 0.001 | 384.347 | 3,237.897 | 0.304 |
| 1,000,000 | reference | 3,319.680 | 10.528 | 139.434 | 150.318 | 3,470.563 | 0.565 |

| Rows | Arm | Peak RSS (MiB) | Retained WAL (bytes) | Process-attributed durable interval writes (MiB) | Main file (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | prior-default | 11.578 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-default | 11.516 | 0 | 5.512 | 1.453 |
| 10,000 | candidate-ordinary | 11.562 | 0 | 5.512 | 1.453 |
| 10,000 | prior-cow | 11.609 | 0 | 4.168 | 1.453 |
| 10,000 | candidate-cow | 11.516 | 0 | 4.168 | 1.453 |
| 10,000 | reference | 8.078 | 968,232 | 1.848 | 0.918 |
| 100,000 | prior-default | 13.969 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-default | 13.891 | 0 | 52.902 | 16.344 |
| 100,000 | candidate-ordinary | 14.031 | 0 | 52.902 | 16.344 |
| 100,000 | prior-cow | 14.016 | 0 | 36.645 | 16.344 |
| 100,000 | candidate-cow | 13.922 | 0 | 36.645 | 16.344 |
| 100,000 | reference | 9.344 | 11,840,912 | 14.520 | 11.227 |
| 400,000 | prior-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-default | 14.062 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-ordinary | 14.094 | 0 | 220.312 | 70.359 |
| 400,000 | prior-cow | 14.125 | 0 | 149.957 | 70.359 |
| 400,000 | candidate-cow | 13.969 | 0 | 149.957 | 70.359 |
| 400,000 | reference | 9.641 | 50,564,792 | 56.188 | 47.941 |
| 1,000,000 | prior-default | 14.125 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-default | 14.078 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-ordinary | 14.062 | 0 | 547.191 | 178.422 |
| 1,000,000 | prior-cow | 14.141 | 0 | 368.617 | 178.422 |
| 1,000,000 | candidate-cow | 14.047 | 0 | 368.617 | 178.422 |
| 1,000,000 | reference | 9.734 | 128,008,432 | 123.469 | 121.367 |

| Rows | Candidate arm | Paired acknowledgement ratio | Paired durable ratio | Paired peak RSS ratio | Paired commit write ratio |
| ---: | --- | ---: | ---: | ---: | ---: |
| 10,000 | candidate-default | 0.818 | 0.818 | 0.995 | 1.000 |
| 10,000 | candidate-ordinary | 0.878 | 0.879 | 0.997 | 1.000 |
| 10,000 | candidate-cow | 0.899 | 0.899 | 0.993 | 1.000 |
| 100,000 | candidate-default | 0.880 | 0.880 | 0.996 | 1.000 |
| 100,000 | candidate-ordinary | 0.908 | 0.908 | 1.002 | 1.000 |
| 100,000 | candidate-cow | 0.716 | 0.716 | 0.994 | 1.000 |
| 400,000 | candidate-default | 0.800 | 0.800 | 1.002 | 1.000 |
| 400,000 | candidate-ordinary | 0.945 | 0.945 | 1.002 | 1.469 |
| 400,000 | candidate-cow | 0.700 | 0.700 | 0.989 | 1.000 |
| 1,000,000 | candidate-default | 0.690 | 0.690 | 1.000 | 1.000 |
| 1,000,000 | candidate-ordinary | 0.848 | 0.848 | 0.998 | 1.484 |
| 1,000,000 | candidate-cow | 0.657 | 0.657 | 0.992 | 1.000 |

Ratios are medians of repetition-matched candidate divided by prior observations.
Raw observations, exact commands, executable identities and native environment are retained.
The candidate forced ordinary is paired with the prior default. Native metadata policy and storage
bytes are qualified separately by the native fault witness. Physical media
durability qualification is independent of these local performance observations.

## Direct terminal grouped JOIN

Four alternating prior/candidate pairs per layout at each of 1,000, 10,000 and
100,000 rows. The native Release analytical workload is unchanged. Every
process verifies its complete analytical result oracle, including each of the
eight direct JOIN groups in every measured call. The other four measured
queries retain their own ordinary result oracles and timing populations.

Each process contributes the median of 20, 8 or 3 query calls respectively.
The paired ratio is the median of candidate/prior within the four paired
processes, with the full observed range supplied separately. The ordinal and
group charges still precede every result demand. The retained representative
and checked SUM proof remove the member coordinate stream for the admitted
terminal shape. Typed source preparation, source scratch and the ordinary
signed matcher remain within their original boundaries.

| Rows | Layout | Calls per process | Prior grouped JOIN (ms) | Candidate (ms) | Paired ratio [min, max] | Prior / candidate process peak RSS (MiB) | Prior / candidate process attributed writes (MiB) |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1,000 | delta | 20 | 0.127094 | 0.123542 | 0.9781 [0.9477, 1.2446] | 9.883 / 9.734 | 0.000 / 0.000 |
| 1,000 | consolidated | 20 | 0.161209 | 0.157219 | 0.9749 [0.9662, 0.9881] | 10.070 / 10.062 | 0.000 / 0.000 |
| 10,000 | delta | 8 | 2.662917 | 2.168906 | 0.8166 [0.8119, 0.8198] | 11.797 / 11.695 | 2.000 / 1.844 |
| 10,000 | consolidated | 8 | 2.835354 | 2.371844 | 0.8439 [0.8271, 0.8494] | 12.078 / 12.094 | 2.000 / 1.844 |
| 100,000 | delta | 3 | 21.159417 | 18.230250 | 0.8818 [0.8004, 0.9177] | 37.578 / 37.422 | 9.035 / 6.902 |
| 100,000 | consolidated | 3 | 23.338708 | 20.726271 | 0.8842 [0.8065, 0.9479] | 37.812 / 37.766 | 9.035 / 6.902 |

Peak RSS, CPU and attributed I/O apply to the complete process, including
setup, the separate consolidation when selected and all five query families.
The grouped JOIN interval begins with the query demand and finishes when its
owned result is returned. The full paired CSV preserves the other query
medians, latency extrema, attributed disk transfers and peak RSS. The original
shape limits, exact work checks and first overflow remain separate obligations.

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/grouped-join-summary.csv) · [Exact commands](grouped-join-commands.jsonl) · [Environment and binary identity](grouped-join-environment.json) · [Runner](grouped-join-campaign.py).

## Checked BIGINT-pair index refinement, canonical profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

This separate profile executes one first negative query immediately after the acknowledged seed, before closing its owner. The entire subsequent reopen and mutation sequence remains verified. Values must be compared within this profile because that extra query can warm persisted pages.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 120.3750 | 109.6660 | 22.3750 | 0.9110 | 5.3520 |
| load_ms | 12.8614 | 12.8081 | 13.4183 | 0.9950 | 0.9556 |
| reopen_ms | 0.2090 | 0.1948 | 0.5112 | 0.9705 | 0.3812 |
| hit_us | 14.5000 | 14.7705 | 5.8750 | 1.0174 | 2.5141 |
| miss_ms | 0.0018 | 0.0019 | 0.0050 | 1.0502 | 0.3765 |
| first_miss_ms | 0.0792 | 0.0670 | 0.0054 | 0.8749 | 12.7699 |
| later_miss_us | 1.5000 | 1.4580 | 4.9160 | 0.9720 | 0.2991 |
| update_prepare_ms | 0.2143 | 0.2182 | 0.0188 | 1.0121 | 11.9718 |
| update_durable_ms | 12.7580 | 12.5513 | 9.9535 | 0.9838 | 1.1760 |
| delete_prepare_ms | 0.0952 | 0.0909 | 0.0141 | 1.0371 | 7.1703 |
| delete_durable_ms | 10.8889 | 10.1740 | 10.9973 | 0.9090 | 0.9280 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6406 | 8.7188 | 7.0469 | 1.0090 | 1.2395 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 109.3750 | 102.1250 | 18.3340 | 0.8903 | 5.5703 |
| load_ms | 22.7530 | 21.9946 | 18.0856 | 1.0022 | 1.1455 |
| reopen_ms | 0.2005 | 0.2030 | 0.4935 | 1.0214 | 0.4123 |
| hit_us | 16.0830 | 15.7080 | 7.1255 | 0.9840 | 2.2045 |
| miss_ms | 0.0020 | 0.0021 | 0.0051 | 1.0756 | 0.4099 |
| first_miss_ms | 0.6076 | 0.4523 | 0.0054 | 0.7438 | 83.5103 |
| later_miss_us | 1.6660 | 1.6250 | 5.0420 | 0.9754 | 0.3223 |
| update_prepare_ms | 0.8431 | 0.8173 | 0.0181 | 0.9694 | 44.0054 |
| update_durable_ms | 12.4735 | 11.7111 | 10.9339 | 1.0071 | 1.0887 |
| delete_prepare_ms | 0.0905 | 0.0853 | 0.0141 | 0.9669 | 6.0384 |
| delete_durable_ms | 10.0074 | 11.0480 | 10.0526 | 1.0956 | 1.0774 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4531 | 10.5312 | 7.4062 | 1.0090 | 1.4189 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 144.0000 | 135.6250 | 20.7090 | 1.0032 | 6.2754 |
| load_ms | 100.5036 | 100.1997 | 77.3582 | 0.9970 | 1.2953 |
| reopen_ms | 0.2673 | 0.2718 | 0.4931 | 1.0191 | 0.5415 |
| hit_us | 15.6875 | 15.8125 | 7.0835 | 0.9947 | 2.2290 |
| miss_ms | 0.0022 | 0.0024 | 0.0055 | 1.0368 | 0.4285 |
| first_miss_ms | 5.9304 | 4.3566 | 0.0077 | 0.7346 | 567.3596 |
| later_miss_us | 1.7080 | 1.7500 | 5.4580 | 1.0252 | 0.3256 |
| update_prepare_ms | 7.4440 | 7.3867 | 0.0173 | 0.9923 | 412.9721 |
| update_durable_ms | 15.7989 | 15.7332 | 11.7345 | 0.9860 | 1.3408 |
| delete_prepare_ms | 0.0936 | 0.0917 | 0.0164 | 1.0071 | 5.7743 |
| delete_durable_ms | 10.8986 | 9.9710 | 11.9444 | 0.9158 | 0.8348 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3281 | 14.3438 | 9.5469 | 1.0044 | 1.5025 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| canonical_miss_us | 162.4170 | 150.7090 | 68.2090 | 0.9312 | 2.2095 |
| load_ms | 818.4165 | 811.2411 | 708.7503 | 0.9965 | 1.1445 |
| reopen_ms | 0.2824 | 0.2892 | 0.5800 | 1.0241 | 0.4985 |
| hit_us | 20.5210 | 20.6040 | 7.1665 | 1.0157 | 2.8750 |
| miss_ms | 0.0113 | 0.0106 | 0.0051 | 0.9337 | 2.0816 |
| first_miss_ms | 64.0699 | 47.6298 | 0.0058 | 0.7443 | 8,162.6315 |
| later_miss_us | 1.9170 | 1.7920 | 5.0410 | 0.9776 | 0.3612 |
| update_prepare_ms | 80.3835 | 79.7491 | 0.0248 | 0.9936 | 3,211.4156 |
| update_durable_ms | 16.8028 | 17.8647 | 11.4671 | 0.8963 | 1.3679 |
| delete_prepare_ms | 0.1322 | 0.1252 | 0.0210 | 0.8648 | 5.4034 |
| delete_durable_ms | 11.9610 | 10.8325 | 10.9766 | 0.9766 | 0.9869 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4375 | 14.3906 | 9.5469 | 0.9968 | 1.5074 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-canonical-summary.csv) · [Commands](pair-canonical-commands.jsonl) · [Environment](pair-canonical-environment.json).

## Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 14.1351 | 12.9648 | 13.6306 | 0.9386 | 0.9457 |
| reopen_ms | 0.2378 | 0.2327 | 0.5804 | 0.8938 | 0.3952 |
| hit_us | 16.7085 | 16.7705 | 6.7500 | 1.0000 | 2.4907 |
| miss_ms | 0.0022 | 0.0021 | 0.0057 | 0.9251 | 0.3680 |
| first_miss_ms | 0.0913 | 0.0736 | 0.0061 | 0.8334 | 11.8578 |
| later_miss_us | 1.7500 | 1.7080 | 5.6670 | 0.9195 | 0.2979 |
| update_prepare_ms | 0.2512 | 0.2501 | 0.0189 | 0.9954 | 13.3930 |
| update_durable_ms | 11.7475 | 12.6533 | 11.8885 | 1.0771 | 1.0643 |
| delete_prepare_ms | 0.1180 | 0.0927 | 0.0216 | 0.7850 | 5.2585 |
| delete_durable_ms | 10.9116 | 9.9913 | 10.9712 | 0.9157 | 0.9042 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.6719 | 8.7188 | 7.0781 | 1.0054 | 1.2318 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.1075 | 21.8529 | 18.0788 | 1.0007 | 1.1629 |
| reopen_ms | 0.2045 | 0.2000 | 0.5002 | 0.9965 | 0.4210 |
| hit_us | 15.8960 | 16.2910 | 6.7920 | 1.0393 | 2.3986 |
| miss_ms | 0.0021 | 0.0020 | 0.0050 | 0.9796 | 0.4093 |
| first_miss_ms | 0.5878 | 0.4538 | 0.0054 | 0.7532 | 83.7951 |
| later_miss_us | 1.6670 | 1.7080 | 4.9160 | 1.0006 | 0.3445 |
| update_prepare_ms | 0.8250 | 0.8267 | 0.0152 | 1.0021 | 54.9071 |
| update_durable_ms | 15.4113 | 11.7370 | 11.0062 | 0.7610 | 1.0656 |
| delete_prepare_ms | 0.0849 | 0.0960 | 0.0163 | 1.0186 | 4.9103 |
| delete_durable_ms | 8.9072 | 10.8956 | 9.9972 | 1.2232 | 1.0899 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4531 | 10.5156 | 7.4062 | 1.0075 | 1.4198 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 101.9731 | 101.3017 | 75.9950 | 0.9686 | 1.3119 |
| reopen_ms | 0.2824 | 0.2861 | 0.4840 | 1.0239 | 0.5652 |
| hit_us | 16.0625 | 15.8125 | 7.4370 | 0.9844 | 2.0902 |
| miss_ms | 0.0025 | 0.0025 | 0.0051 | 1.0085 | 0.4798 |
| first_miss_ms | 5.9363 | 4.3455 | 0.0085 | 0.7286 | 514.6618 |
| later_miss_us | 1.7910 | 1.6250 | 5.0000 | 0.9073 | 0.3277 |
| update_prepare_ms | 7.4577 | 7.3416 | 0.0175 | 0.9836 | 417.6742 |
| update_durable_ms | 14.1234 | 16.0197 | 10.8546 | 1.1164 | 1.4758 |
| delete_prepare_ms | 0.0994 | 0.0922 | 0.0159 | 0.9279 | 5.5065 |
| delete_durable_ms | 9.9492 | 8.9978 | 11.8948 | 0.9044 | 0.8056 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3438 | 14.3281 | 9.5156 | 1.0000 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 818.0430 | 804.6628 | 711.9226 | 0.9835 | 1.1316 |
| reopen_ms | 0.3091 | 0.2999 | 0.6685 | 0.9724 | 0.4547 |
| hit_us | 21.1045 | 20.6870 | 8.0625 | 0.9802 | 2.5762 |
| miss_ms | 0.0112 | 0.0108 | 0.0051 | 0.9627 | 2.0924 |
| first_miss_ms | 63.6267 | 47.6879 | 0.0057 | 0.7507 | 8,306.8550 |
| later_miss_us | 2.0000 | 1.8340 | 5.0000 | 0.9781 | 0.3666 |
| update_prepare_ms | 80.5403 | 79.8038 | 0.0256 | 0.9927 | 3,119.4071 |
| update_durable_ms | 14.9229 | 16.8468 | 11.9349 | 1.1248 | 1.5517 |
| delete_prepare_ms | 0.1233 | 0.1186 | 0.0205 | 0.9473 | 5.8086 |
| delete_durable_ms | 11.8910 | 10.8985 | 11.9392 | 0.9165 | 0.9845 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4219 | 14.4062 | 9.5312 | 0.9989 | 1.5131 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).

## Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.1821 | 0.1879 | 0.0135 | 1.0632 | 13.9167 |
| load_ms | 12.8639 | 12.8760 | 11.5750 | 0.9430 | 1.1124 |
| reopen_ms | 0.2118 | 0.2028 | 0.5232 | 0.9573 | 0.3775 |
| hit_us | 14.4170 | 14.7290 | 5.9165 | 1.0216 | 2.5340 |
| miss_ms | 0.0019 | 0.0018 | 0.0052 | 1.0243 | 0.3441 |
| first_miss_ms | 0.0914 | 0.0676 | 0.0053 | 0.8242 | 12.7708 |
| later_miss_us | 1.4590 | 1.5420 | 5.0830 | 1.0890 | 0.3009 |
| update_prepare_ms | 0.0591 | 0.0623 | 0.0150 | 1.0536 | 4.3714 |
| update_durable_ms | 12.7487 | 11.7857 | 10.8404 | 0.9870 | 1.0872 |
| delete_prepare_ms | 0.0843 | 0.0822 | 0.0131 | 0.9599 | 8.6154 |
| delete_durable_ms | 10.8765 | 11.7937 | 10.0698 | 1.0980 | 1.1712 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5156 | 0.5156 | 0.0391 | 1.0000 | 13.2000 |
| peak_rss_mib | 8.7031 | 8.7031 | 7.0469 | 1.0018 | 1.2373 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.7812 | 0.7812 | 0.2070 | 1.0000 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 0.8022 | 0.7599 | 0.0121 | 0.9408 | 65.6804 |
| load_ms | 22.0326 | 20.9279 | 18.0847 | 0.9465 | 1.1532 |
| reopen_ms | 0.2090 | 0.2060 | 0.5375 | 0.9858 | 0.3833 |
| hit_us | 16.5000 | 15.4795 | 6.8330 | 0.9230 | 2.2363 |
| miss_ms | 0.0023 | 0.0021 | 0.0050 | 0.9008 | 0.4166 |
| first_miss_ms | 0.6123 | 0.4264 | 0.0054 | 0.6834 | 77.5892 |
| later_miss_us | 1.7500 | 1.5830 | 4.9580 | 0.8806 | 0.3247 |
| update_prepare_ms | 0.0633 | 0.0542 | 0.0143 | 0.8553 | 4.1011 |
| update_durable_ms | 14.4648 | 11.7088 | 10.8936 | 0.9616 | 1.0027 |
| delete_prepare_ms | 0.0937 | 0.0946 | 0.0089 | 1.0262 | 10.7591 |
| delete_durable_ms | 10.0292 | 9.9646 | 11.0489 | 1.0169 | 0.8973 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2656 | 1.2656 | 0.2617 | 1.0000 | 4.8358 |
| peak_rss_mib | 10.4844 | 10.5000 | 7.4219 | 1.0030 | 1.4147 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 2.8711 | 2.8711 | 0.6367 | 1.0000 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 7.3720 | 7.3307 | 0.0130 | 0.9944 | 565.7284 |
| load_ms | 103.6055 | 101.5171 | 77.1329 | 0.9514 | 1.3004 |
| reopen_ms | 0.2793 | 0.2778 | 0.5112 | 0.9906 | 0.5327 |
| hit_us | 15.3130 | 15.7505 | 7.4370 | 1.0163 | 2.1179 |
| miss_ms | 0.0023 | 0.0026 | 0.0053 | 1.1263 | 0.4942 |
| first_miss_ms | 5.8883 | 4.3751 | 0.0080 | 0.7529 | 554.1406 |
| later_miss_us | 1.7080 | 1.7090 | 5.0830 | 1.0006 | 0.3223 |
| update_prepare_ms | 0.0683 | 0.0668 | 0.0180 | 1.0781 | 3.7043 |
| update_durable_ms | 15.1908 | 15.8691 | 10.8081 | 1.0311 | 1.4683 |
| delete_prepare_ms | 0.0900 | 0.0887 | 0.0147 | 0.9861 | 6.0337 |
| delete_durable_ms | 10.9860 | 10.8953 | 10.7163 | 0.9156 | 1.0009 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7656 | 8.7656 | 2.8750 | 1.0000 | 3.0489 |
| peak_rss_mib | 14.3438 | 14.3281 | 9.5312 | 1.0011 | 1.5041 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 30.6055 | 30.6055 | 5.9141 | 1.0000 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 80.3553 | 80.1037 | 0.0133 | 0.9969 | 6,026.9136 |
| load_ms | 807.7009 | 798.4565 | 718.9388 | 0.9928 | 1.1100 |
| reopen_ms | 0.3089 | 0.3044 | 0.6265 | 0.9656 | 0.5036 |
| hit_us | 20.2915 | 20.4165 | 7.9375 | 1.0062 | 2.6299 |
| miss_ms | 0.0098 | 0.0120 | 0.0051 | 1.2830 | 2.3593 |
| first_miss_ms | 64.3245 | 47.3324 | 0.0058 | 0.7358 | 8,173.4445 |
| later_miss_us | 1.9580 | 1.9170 | 5.0000 | 0.9791 | 0.3834 |
| update_prepare_ms | 0.1141 | 0.1161 | 0.0211 | 1.0175 | 5.6982 |
| update_durable_ms | 15.8690 | 16.8876 | 11.8490 | 1.0624 | 1.4229 |
| delete_prepare_ms | 0.1283 | 0.1066 | 0.0177 | 0.8543 | 6.4156 |
| delete_durable_ms | 10.8717 | 10.8943 | 10.0760 | 1.0037 | 1.1039 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0625 | 84.0625 | 29.3867 | 1.0000 | 2.8606 |
| peak_rss_mib | 14.4375 | 14.4062 | 9.5312 | 0.9978 | 1.5115 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 219.7109 | 219.7109 | 85.3047 | 1.0000 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).

## Explicit physical maintenance after consolidation

Three independent alternating pairs per size use the same byte-copied predecessor seed, on an admitted Darwin filesystem. A 30-BIGINT HYBRID table is consolidated and two additional committed catalog generations advance the retained predecessor horizon. The prior arm checkpoints a settled seed. The candidate invokes explicit sparse maintenance including checkpoint, both checked graph walks, the submitted native ranges and the final full barrier. The prior observation controls setup and idle physical space. It performs no equivalent physical-space release.

| Live rows | Logical MiB | Prior allocated MiB | Candidate allocated before → after MiB | Actual allocated saving MiB | Submitted pages | Candidate wall ms | Candidate CPU ms | Candidate peak RSS MiB |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 1.000 | 1.000 | 1.000 → 0.750 | 0.250 | 16 | 7.254 | 0.456 | 6.188 |
| 10,000 | 3.766 | 3.766 | 3.766 → 1.922 | 1.844 | 118 | 9.550 | 1.556 | 6.219 |
| 100,000 | 33.031 | 33.031 | 33.031 → 16.719 | 16.312 | 1,044 | 23.061 | 13.780 | 6.219 |
| 999,999 | 325.969 | 325.969 | 325.969 → 164.891 | 161.078 | 10,309 | 154.719 | 145.182 | 6.266 |

At 999,999 rows, the median reduction in descriptor-attributed allocated bytes is 49.4% with per-pair saving 161.078–161.078 MiB. The native count includes already sparse addresses on a repeated request. Logical file length and durable allocation authority remain unchanged. Actual retained filesystem snapshots, clones and device allocation can change the physical benefit.

The independent population verifies every typed cell and both marker fields in separately reopened processes before and after each trial. The native candidate rejects a retained old snapshot while preserving the old and current exact values. A fresh seed has canonical nonzero images at the submitted coordinates. Both 16-KiB anchors and every unchanged image retain their exact bytes. Every changed whole page reads as zero, the exact changed count equals the submitted count, and the WAL is empty. Within each scale the full seed digest is identical across arms and the final digest is stable per arm. Physical allocation comes from Darwin st_blocks times 512 bytes, independently of the unchanged logical extent. Process counters cover the single maintenance boundary in each fresh process. Peak RSS is that process high water. It excludes the separate setup and exact-check processes.

[Raw records](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-raw.jsonl) · [Paired summary](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/sparse-release-summary.csv) · [Environment](sparse-release-environment.json) · [Commands](sparse-release-commands.jsonl) · [Build identity](sparse-release-build-identity.json) · [Probe](sparse-release-probe.cpp) · [Reproduction](sparse-release-reproduction.md).
