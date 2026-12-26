# Qualificazione appaiata V3 di commit, chiavi composte e proiezioni tipizzate

759 osservazioni native accettate. La matrice generale comprende 355 osservazioni in 25 profili completi. Le misure mirate comprendono 144 osservazioni sul commit, 72 sugli indici composti e 180 su JOIN e proiezioni, con 8 osservazioni diagnostiche aggiuntive da 1 GiB.
Revisione di base `189874f1e7c71f7783b82c4f9c540b000d3f7851`. Manifesto candidato `297cc4a108455078b89fb259212ce25342cca2f5e17f910aa25864ab80859a8c`.

[Tabella CSV completa](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/paired-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/paired-raw.jsonl.gz) · [Ambiente e identità](environment.json) · [Comandi](commands.jsonl) · [Esito](outcome.json)

Le osservazioni ruotano i cinque bracci sullo stesso host Apple nativo Release, con i medesimi input, confini e oracoli. I confronti sono mediane separate delle osservazioni indipendenti. C/P mostra la mediana dei rapporti candidato/precedente delle coppie, seguita dal minimo e massimo osservati. Per le latenze e le risorse un rapporto sotto 1 indica riduzione. Per il throughput un rapporto sopra 1 indica incremento. Le misure di CPU, energia e traffico I/O sono attribuite al processo. P95 e P99 descrivono le popolazioni di campioni ammesse. Le misure di recupero riguardano il processo, e la grande estensione riguarda partizioni distinte, con cache fisica gestita dal sistema operativo.

## Ottimizzazioni mirate

| Indicatore e confine | Precedente | Candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 10k delta, 24 scritture indipendenti, comprese letture e checkpoint (ms) | 288,199 | 155,408 | 99,191 |
| 100k consolidato, 24 scritture indipendenti, carico completo (ms) | 421,000 | 301,104 | 96,336 |
| 1M, UPDATE su chiave composta, preparazione dopo verifica (µs) | 695.739,917 | 107,083 | 20,625 |
| 1M, DELETE su chiave composta, preparazione dopo verifica (µs) | 705.543,750 | 107,250 | 22,916 |
| 1M, UPDATE su chiave composta, commit e checkpoint (ms) | 21,472 | 14,512 | 11,020 |
| 1M, DELETE su chiave composta, commit e checkpoint (ms) | 16,842 | 11,905 | 10,949 |
| 100k, proiezione ordinata delta, chiamate ripetute (µs) | 6.218,167 | 20,625 | 16,292 |
| 100k, proiezione ordinata consolidata, prima chiamata (ms) | 10,745 | 9,077 | 0,052 |
| 100k, JOIN su due colonne consolidate, prima chiamata (ms) | 10,512 | 9,391 | 0,097 |

Le campagne mirate mantengono separati il tempo di preparazione, l'acknowledgement, il checkpoint, il carico completo e il picco RSS. La selezione automatica del redo riduce del 29,8–46,7% il tempo complessivo appaiato dei quattro profili di 24 scritture. Il P99 di acknowledgement aumenta nei controlli, con +19,6% a 100k consolidato; la crescita del file principale è circa 0,36 MiB. La preparazione composta a freddo include il censimento di verifica; a un milione di righe il primo UPDATE richiede 478,467 ms. La proiezione selettiva delta a caldo riutilizza la verifica esatta dello stesso proprietario; la prima chiamata resta significativamente più costosa del riferimento. I risultati sono descrittivi delle forme ammesse.

## Sintesi dei divari prioritari

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Letture completate | op/s | 448.745,51 → 449.817,46 | 0.998× [0.984, 1.055] | 363.674,07 → 363.577,17 | 1.004× [0.997, 1.014] | 362.250,84 |
| Lettura completata · P50 | µs | 18,604 → 18,250 | 0.981× [0.965, 1.000] | 25,167 → 25,188 | 1.001× [0.984, 1.016] | 15,271 |
| Lettura completata · P99 | µs | 55,542 → 58,166 | 1.047× [0.983, 1.070] | 87,125 → 89,500 | 1.049× [0.977, 1.072] | 81,250 |
| Letture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 710,21 → 703,50 | 0.991× [0.977, 1.015] | 734,04 → 742,87 | 1.016× [1.003, 1.025] | 615,68 |
| Picco RSS del processo a fine telemetria | MiB | 11,188 → 11,250 | 1.007× [0.997, 1.011] | 12,531 → 12,609 | 1.008× [1.006, 1.010] | 8,250 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scritture completate, checkpoint finale incluso | op/s | 86,12 → 166,17 | 2.081× [1.810, 2.087] | 82,10 → 171,24 | 2.077× [1.842, 2.086] | 232,62 |
| Operazioni completate, checkpoint finale incluso | op/s | 688,96 → 1.329,39 | 2.081× [1.810, 2.087] | 656,79 → 1.369,89 | 2.077× [1.842, 2.086] | 1.860,92 |
| Letture completate | op/s | 602,84 → 1.238,78 | 2.216× [1.926, 2.221] | 574,69 → 1.266,43 | 2.204× [1.966, 2.220] | 1.756,64 |
| Scrittura completata · P95 | ms | 14,828 → 16,021 | 1.080× [1.010, 1.352] | 13,873 → 16,151 | 1.163× [1.074, 1.219] | 6,082 |
| Lettura completata · P99 | µs | 286,583 → 283,792 | 0.975× [0.867, 1.179] | 505,250 → 486,750 | 1.045× [0.941, 1.072] | 140,875 |
| Scritture con esito busy | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Occupazione CPU del processo | % | 9,36 → 16,30 | 1.742× [1.666, 2.036] | 10,81 → 17,33 | 1.792× [1.437, 2.012] | 9,15 |
| Picco RSS del processo a fine telemetria | MiB | 10,953 → 11 | 1.006× [1.000, 1.009] | 12,188 → 12,203 | 1.001× [0.996, 1.013] | 7,812 |

### Scala e persistenza — 1.000.000 righe × 30 colonne

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Righe caricate | righe/s | 354.771,2 → 355.265,3 | 0.994× [0.992, 1.009] | 353.964,1 → 353.375,0 | 1.009× [0.995, 1.016] | 309.890,1 |
| Commit e checkpoint | ms | 518,692 → 532,926 | 1.039× [0.983, 1.067] | 527,910 → 514,523 | 0.971× [0.957, 1.016] | 113,309 |
| Righe durevoli | righe/s | 299.633,5 → 298.812,7 | 0.996× [0.989, 0.997] | 298.630,2 → 299.009,3 | 1.005× [1.000, 1.021] | 299.378,0 |
| Righe, tutte le fasi previste | righe/s | 299.633,5 → 298.812,7 | 0.996× [0.989, 0.997] | 224.559,0 → 224.021,6 | 1.002× [0.996, 1.009] | 299.378,0 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,371 → 2,374 | 1.001× [1.000, 1.012] | 4,580 → 4,580 | 1.000× [0.993, 1.000] | 0,881 |
| Picco RSS del processo a fine telemetria | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,469 → 15,656 | 1.012× [1.006, 1.015] | 11,969 |
| Riapertura | ms | 0,335 → 0,297 | 0.889× [0.757, 1.258] | 0,373 → 0,372 | 0.992× [0.832, 1.049] | 1,006 |
| SUM filtrata · prima chiamata | ms | 80,277 → 80,839 | 0.987× [0.965, 1.132] | 80,589 → 80,452 | 0.985× [0.954, 1.006] | 58,457 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 119,750 → 129,458 | 1.080× [0.946, 1.228] | 290,917 → 319,167 | 1.024× [0.979, 1.132] | 168,250 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,625 → 2,292 | 0.841× [0.833, 1.057] | 2,667 → 2,750 | 1.000× [0.896, 1.031] | 22 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · P50 | ms | 9,556 → 10,820 | 1.129× [1.023, 1.155] | 12,079 → 12,782 | 1.044× [1.041, 1.127] | 10,590 |
| Ordinamento non indicizzato · P50 | ms | 22,479 → 23,225 | 1.033× [1.003, 1.040] | 24,886 → 25,493 | 1.025× [1.011, 1.053] | 33,752 |
| JOIN e aggregazione · P50 | ms | 20,301 → 20,485 | 1.012× [1.002, 1.021] | 22,822 → 22,798 | 1.008× [0.949, 1.049] | 23,566 |
| JOIN di tre tabelle · P50 | µs | 79,958 → 115,416 | 1.210× [1.182, 1.638] | 110,708 → 113,750 | 0.971× [0.919, 1.214] | 46,458 |
| Funzione finestra di rango · P50 | µs | 97,250 → 101,083 | 1.045× [1.039, 1.055] | 127,500 → 128,083 | 0.994× [0.987, 1.058] | 130,750 |
| Picco RSS del processo a fine telemetria | MiB | 28,922 → 37,438 | 1.293× [1.001, 1.295] | 29,172 → 37,688 | 1.294× [1.292, 1.298] | 26,578 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica)

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Durata totale del caricamento | s | 4,600 → 4,478 | 0.973× [0.973, 0.973] | 4,835 → 7,701 | 1.593× [1.593, 1.593] | 6,638 |
| Durata totale della scansione | ms | 386,756 → 392,272 | 1.014× [1.014, 1.014] | 385,901 → 382,114 | 0.990× [0.990, 0.990] | 408,601 |
| Lettura logica con aperture e verifica | GiB/s | 2,586 → 2,549 | 0.986× [0.986, 0.986] | 2,591 → 2,617 | 1.010× [1.010, 1.010] | 2,447 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Picco RSS del processo a fine telemetria | MiB | 56,594 → 56,547 | 0.999× [0.999, 0.999] | 56,484 → 56,500 | 1.000× [1.000, 1.000] | 45,656 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,720 → 2,742 | 1.008× [1.008, 1.008] | 2,736 → 2,744 | 1.003× [1.003, 1.003] | 7,213 |

## Risultati completi per profilo

### Client concorrenti, sole letture — 10.000 righe, 1 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0,250 | — | 0 → 0,209 | — | 13,458 |
| Operazioni completate (totale) | op/s | 137.890,77 → 138.306,76 | 1.011× [1.003, 1.034] | 80.157,61 → 80.715,72 | 1.007× [0.956, 1.018] | 244.829,65 |
| Letture completate | op/s | 137.890,77 → 138.306,76 | 1.011× [1.003, 1.034] | 80.157,61 → 80.715,72 | 1.007× [0.956, 1.018] | 244.829,65 |
| Lettura completata · frequenza di servizio | op/s | 142.200,02 → 142.239,05 | 1.007× [1.000, 1.027] | 81.551,49 → 82.171,09 | 1.008× [0.954, 1.017] | 258.303,81 |
| Preparazione | ms | 25,003 → 27,304 | 1.069× [1.059, 1.131] | 43,463 → 44,202 | 1.017× [0.913, 1.091] | 18,964 |
| Durata totale del carico | ms | 1,857 → 1,851 | 0.989× [0.967, 0.997] | 3,194 → 3,172 | 0.993× [0.982, 1.046] | 1,046 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 256 → 256 | 1.000× [1.000, 1.000] | 256 → 256 | 1.000× [1.000, 1.000] | 256 |
| Lettura completata · P50 | µs | 11,396 → 11,396 | 1.000× [0.998, 1.007] | 20,458 → 18,542 | 0.921× [0.886, 1.031] | 3,750 |
| Lettura completata · P95 | µs | 15 → 14,250 | 0.950× [0.894, 1.015] | 25,500 → 26,209 | 1.033× [0.984, 1.060] | 4,250 |
| Lettura completata · P99 | µs | 24,666 → 19,958 | 0.851× [0.747, 1.011] | 41,084 → 39,333 | 0.994× [0.924, 1.000] | 7,041 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 0,917 | 1.000× [0.956, 1.001] | 0,917 → 0,916 | 0.999× [0.956, 1.046] | 3,500 |
| Lettura completata · massimo dei campioni | µs | 39,458 → 38,500 | 0.976× [0.855, 1.097] | 73,542 → 71,292 | 0.969× [0.858, 1.095] | 14,167 |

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
| Picco RSS | MiB | 9,594 → 9,594 | 1.002× [0.998, 1.007] | 10 → 10,094 | 1.009× [1.009, 1.009] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1119 → 1,1072 | 0.999× [0.995, 1.015] | 1,1019 → 1,0740 | 0.967× [0.959, 1.004] | 1,3853 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 2 → 1 | 0.500× [0.500, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 1 |
| CPU di sistema | µs | 420 → 417 | 0.993× [0.917, 1.004] | 340 → 358 | 1.053× [0.926, 1.081] | 336 |
| CPU totale | ms | 1,898 → 1,882 | 0.992× [0.968, 0.992] | 3,224 → 3,193 | 0.990× [0.983, 1.042] | 1,071 |
| CPU utente | ms | 1,461 → 1,443 | 0.988× [0.983, 0.991] | 2,870 → 2,854 | 0.999× [0.975, 1.038] | 0,740 |
| Occupazione CPU del processo | % | 101,85 → 101,93 | 1.001× [0.995, 1.002] | 101,10 → 100,82 | 0.997× [0.997, 1.001] | 103,05 |
| RSS corrente a fine telemetria | MiB | 9,516 → 9,516 | 1.002× [0.998, 1.007] | 9,891 → 9,984 | 1.009× [1.009, 1.010] | 6,844 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 2,065 → 2,049 | 0.989× [0.982, 0.993] | 3,515 → 3,492 | 0.987× [0.953, 1.012] | 1,411 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 17 → 16 | 1.000× [0.824, 1.118] | 24 → 25 | 0.962× [0.958, 1.042] | 4 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,594 → 9,594 | 1.002× [0.998, 1.007] | 10 → 10,094 | 1.009× [1.009, 1.009] | 6,875 |
| Intervallo wall della telemetria | ms | 1,857 → 1,851 | 0.989× [0.967, 0.997] | 3,194 → 3,172 | 0.993× [0.982, 1.046] | 1,046 |

### Client concorrenti, sole letture — 10.000 righe, 2 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0,292 | — | 0 → 0,250 | — | 10,250 |
| Operazioni completate (totale) | op/s | 246.272,25 → 251.875,54 | 1.038× [1.022, 1.086] | 154.581,58 → 153.207,41 | 1.001× [0.986, 1.010] | 326.079,96 |
| Letture completate | op/s | 246.272,25 → 251.875,54 | 1.038× [1.022, 1.086] | 154.581,58 → 153.207,41 | 1.001× [0.986, 1.010] | 326.079,96 |
| Lettura completata · frequenza di servizio | op/s | 126.335,44 → 130.133,44 | 1.040× [1.016, 1.090] | 79.068,40 → 78.117,82 | 0.998× [0.987, 1.007] | 174.558,57 |
| Preparazione | ms | 24,410 → 23,771 | 0.954× [0.944, 1.036] | 40,917 → 39,968 | 0.956× [0.941, 0.993] | 16,615 |
| Durata totale del carico | ms | 2,079 → 2,033 | 0.964× [0.921, 0.979] | 3,312 → 3,342 | 0.999× [0.990, 1.014] | 1,570 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 512 → 512 | 1.000× [1.000, 1.000] | 512 → 512 | 1.000× [1.000, 1.000] | 512 |
| Lettura completata · P50 | µs | 12,584 → 12,208 | 0.975× [0.941, 0.980] | 21,437 → 21,292 | 0.995× [0.991, 1.016] | 4,291 |
| Lettura completata · P95 | µs | 16,167 → 14,166 | 0.861× [0.831, 1.031] | 25,625 → 25,917 | 1.005× [0.956, 1.011] | 12,209 |
| Lettura completata · P99 | µs | 30,042 → 28,791 | 0.958× [0.513, 1.009] | 37,917 → 37,542 | 0.977× [0.913, 0.990] | 15,875 |
| Lettura completata · minimo dei campioni | µs | 0,958 → 0,958 | 1.000× [1.000, 1.095] | 0,916 → 0,958 | 1.046× [1.001, 1.143] | 2,292 |
| Lettura completata · massimo dei campioni | µs | 79,458 → 79,083 | 0.995× [0.859, 0.997] | 112,167 → 109 | 0.972× [0.961, 1.062] | 31,959 |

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
| Picco RSS | MiB | 9,797 → 9,812 | 1.002× [0.998, 1.003] | 10,297 → 10,422 | 1.015× [1.011, 1.017] | 7,078 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,8992 → 2,0853 | 1.096× [1.018, 1.952] | 2,0900 → 1,1257 | 1.004× [0.516, 1.047] | 2,1770 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 5 → 4 | 0.800× [0.150, 1.200] | 3 → 4 | 1.000× [0.750, 1.333] | 119 |
| CPU di sistema | ms | 1,070 → 0,992 | 0.910× [0.856, 0.945] | 0,661 → 0,696 | 1.000× [0.984, 1.074] | 1,008 |
| CPU totale | ms | 4,184 → 4,059 | 0.959× [0.935, 0.981] | 6,593 → 6,676 | 1.001× [0.992, 1.018] | 2,926 |
| CPU utente | ms | 3,114 → 3,067 | 0.976× [0.964, 0.994] | 5,945 → 5,932 | 1.001× [0.992, 1.012] | 1,906 |
| Occupazione CPU del processo | % | 200,35 → 200,22 | 1.003× [0.995, 1.015] | 199,40 → 199,79 | 1.002× [1.002, 1.004] | 186,67 |
| RSS corrente a fine telemetria | MiB | 9,609 → 9,625 | 1.002× [0.998, 1.003] | 10,078 → 10,203 | 1.016× [1.011, 1.017] | 7,031 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 4,202 → 4,239 | 1.009× [0.982, 1.911] | 6,923 → 3,762 | 1.003× [0.524, 1.037] | 3,388 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 32 → 26 | 0.839× [0.812, 0.875] | 43 → 43 | 0.977× [0.977, 1.098] | 10 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,797 → 9,812 | 1.002× [0.998, 1.003] | 10,297 → 10,422 | 1.015× [1.011, 1.017] | 7,078 |
| Intervallo wall della telemetria | ms | 2,079 → 2,033 | 0.964× [0.921, 0.979] | 3,312 → 3,342 | 0.999× [0.990, 1.014] | 1,570 |

### Client concorrenti, sole letture — 10.000 righe, 4 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0,292 | — | 0 → 0,250 | — | 11,584 |
| Operazioni completate (totale) | op/s | 422.275,35 → 432.973,28 | 1.011× [0.986, 1.032] | 281.263,90 → 279.539,61 | 1.007× [0.987, 1.032] | 413.166,95 |
| Letture completate | op/s | 422.275,35 → 432.973,28 | 1.011× [0.986, 1.032] | 281.263,90 → 279.539,61 | 1.007× [0.987, 1.032] | 413.166,95 |
| Lettura completata · frequenza di servizio | op/s | 110.799,82 → 112.241,86 | 1.015× [1.001, 1.020] | 72.891,82 → 72.426,84 | 1.006× [0.994, 1.014] | 112.148,88 |
| Preparazione | ms | 27,396 → 25,426 | 0.935× [0.917, 1.017] | 41,290 → 41,960 | 1.024× [0.936, 1.037] | 18,608 |
| Durata totale del carico | ms | 2,425 → 2,365 | 0.989× [0.969, 1.014] | 3,641 → 3,663 | 0.993× [0.969, 1.014] | 2,478 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 → 1.024 | 1.000× [1.000, 1.000] | 1.024 |
| Lettura completata · P50 | µs | 13,583 → 13,625 | 1.003× [0.997, 1.008] | 22,250 → 22,146 | 0.995× [0.988, 1.005] | 7,084 |
| Lettura completata · P95 | µs | 18,750 → 17,583 | 0.938× [0.885, 0.942] | 27,791 → 27,959 | 0.991× [0.977, 1.024] | 20,375 |
| Lettura completata · P99 | µs | 31,333 → 29,208 | 0.932× [0.927, 0.994] | 63,416 → 60,292 | 0.988× [0.875, 1.037] | 27,875 |
| Lettura completata · minimo dei campioni | µs | 1 → 1 | 1.000× [1.000, 1.041] | 0,958 → 1 | 1.044× [1.000, 1.088] | 2,375 |
| Lettura completata · massimo dei campioni | µs | 92,375 → 93 | 1.007× [1.006, 1.064] | 131,417 → 122,958 | 0.936× [0.586, 0.956] | 48,333 |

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
| Picco RSS | MiB | 10,203 → 10,250 | 1.006× [1.003, 1.008] | 11,016 → 11,125 | 1.014× [1.008, 1.016] | 7,406 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 3,8869 → 3,9327 | 1.002× [0.987, 1.013] | 3,9056 → 4,1039 | 1.032× [1.023, 1.156] | 3,2852 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 50 → 35 | 0.776× [0.460, 0.897] | 25 → 19 | 0.815× [0.720, 1.000] | 629 |
| CPU di sistema | ms | 2,529 → 2,451 | 0.970× [0.969, 0.978] | 1,763 → 1,648 | 0.938× [0.935, 1.000] | 3,467 |
| CPU totale | ms | 9,400 → 9,289 | 0.992× [0.986, 0.993] | 14,182 → 14,350 | 0.995× [0.987, 1.013] | 7,658 |
| CPU utente | ms | 6,920 → 6,839 | 1.001× [0.988, 1.002] | 12,575 → 12,702 | 1.004× [0.985, 1.024] | 4,259 |
| Occupazione CPU del processo | % | 387,64 → 392,76 | 1.004× [0.979, 1.017] | 389,54 → 391,74 | 1.003× [0.999, 1.018] | 308,75 |
| RSS corrente a fine telemetria | MiB | 9,797 → 9,844 | 1.006× [1.003, 1.008] | 10,578 → 10,688 | 1.015× [1.009, 1.016] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,426 → 9,301 | 0.990× [0.982, 1.001] | 14,628 → 15,033 | 1.015× [1.000, 1.172] | 8,142 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 55 → 54 | 0.964× [0.909, 1.038] | 87 → 85 | 0.989× [0.955, 1.049] | 25 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,203 → 10,250 | 1.006× [1.003, 1.008] | 11,016 → 11,125 | 1.014× [1.008, 1.016] | 7,406 |
| Intervallo wall della telemetria | ms | 2,425 → 2,365 | 0.989× [0.969, 1.014] | 3,641 → 3,663 | 0.993× [0.969, 1.014] | 2,478 |

### Client concorrenti, sole letture — 10.000 righe, 8 partecipanti, 256 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | µs | 0 → 0,208 | — | 0 → 0,250 | — | 11,834 |
| Operazioni completate (totale) | op/s | 448.745,51 → 449.817,46 | 0.998× [0.984, 1.055] | 363.674,07 → 363.577,17 | 1.004× [0.997, 1.014] | 362.250,84 |
| Letture completate | op/s | 448.745,51 → 449.817,46 | 0.998× [0.984, 1.055] | 363.674,07 → 363.577,17 | 1.004× [0.997, 1.014] | 362.250,84 |
| Lettura completata · frequenza di servizio | op/s | 58.220,46 → 59.206,60 | 1.017× [0.986, 1.048] | 48.554,12 → 47.882,59 | 0.980× [0.962, 1.013] | 47.877,64 |
| Preparazione | ms | 25,961 → 27,650 | 1.049× [1.046, 1.084] | 44,545 → 45,200 | 1.016× [0.981, 1.030] | 19,672 |
| Durata totale del carico | ms | 4,564 → 4,553 | 1.002× [0.948, 1.016] | 5,631 → 5,633 | 0.996× [0.986, 1.003] | 5,654 |
| Scritture completate | op/s | 0 → 0 | — | 0 → 0 | — | 0 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 → 2.048 | 1.000× [1.000, 1.000] | 2.048 |
| Lettura completata · P50 | µs | 18,604 → 18,250 | 0.981× [0.965, 1.000] | 25,167 → 25,188 | 1.001× [0.984, 1.016] | 15,271 |
| Lettura completata · P95 | µs | 39,458 → 38,708 | 0.981× [0.952, 1.006] | 47 → 46,875 | 0.989× [0.971, 1.031] | 58,500 |
| Lettura completata · P99 | µs | 55,542 → 58,166 | 1.047× [0.983, 1.070] | 87,125 → 89,500 | 1.049× [0.977, 1.072] | 81,250 |
| Lettura completata · minimo dei campioni | µs | 1,167 → 1 | 0.999× [0.742, 1.044] | 1,041 → 1,125 | 1.081× [0.999, 1.228] | 2,208 |
| Lettura completata · massimo dei campioni | µs | 190,083 → 175,125 | 0.921× [0.900, 1.203] | 223 → 227,917 | 0.989× [0.972, 1.070] | 129,959 |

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
| Picco RSS | MiB | 11,188 → 11,250 | 1.007× [0.997, 1.011] | 12,531 → 12,609 | 1.008× [1.006, 1.010] | 8,250 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 4,3855 → 4,3451 | 0.990× [0.990, 1.029] | 4,9395 → 5,0057 | 1.010× [1.008, 1.013] | 3,2587 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 834 → 819 | 0.982× [0.885, 1.039] | 412 → 493 | 1.197× [0.909, 1.444] | 1.777 |
| CPU di sistema | ms | 12,563 → 12,147 | 0.967× [0.966, 1.005] | 8,603 → 8,762 | 1.027× [0.908, 1.067] | 22,812 |
| CPU totale | ms | 32,653 → 32,012 | 0.979× [0.963, 1.007] | 41,499 → 41,612 | 1.012× [0.989, 1.028] | 34,933 |
| CPU utente | ms | 20,090 → 19,809 | 0.986× [0.961, 1.008] | 32,572 → 32,850 | 1.011× [0.997, 1.028] | 12,121 |
| Occupazione CPU del processo | % | 710,21 → 703,50 | 0.991× [0.977, 1.015] | 734,04 → 742,87 | 1.016× [1.003, 1.025] | 615,68 |
| RSS corrente a fine telemetria | MiB | 10,344 → 10,406 | 1.008× [1.000, 1.011] | 11,656 → 11,734 | 1.008× [1.007, 1.011] | 8,094 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 20,015 → 19,845 | 0.992× [0.976, 1.006] | 27,926 → 27,894 | 1.010× [0.994, 1.013] | 18,446 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 115 → 113 | 0.991× [0.957, 1.017] | 181 → 181 | 0.995× [0.978, 1.017] | 50 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,188 → 11,250 | 1.007× [0.997, 1.011] | 12,531 → 12,609 | 1.008× [1.006, 1.010] | 8,250 |
| Intervallo wall della telemetria | ms | 4,564 → 4,553 | 1.002× [0.948, 1.016] | 5,631 → 5,633 | 0.996× [0.986, 1.003] | 5,654 |

### Client concorrenti, letture e scritture — 10.000 righe, 2 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 11,507 | — | 0 → 12,123 | — | 4,108 |
| Operazioni completate (totale) | op/s | 168,20 → 387,58 | 2.377× [2.241, 2.391] | 165,62 → 379,00 | 2.148× [2.095, 2.577] | 501,13 |
| Operazioni completate, checkpoint finale incluso | op/s | 168,20 → 362,13 | 2.221× [2.110, 2.224] | 165,62 → 352,26 | 2.023× [1.947, 2.388] | 488,77 |
| Scritture completate, checkpoint finale incluso | op/s | 84,10 → 181,06 | 2.221× [2.110, 2.224] | 82,81 → 176,13 | 2.023× [1.947, 2.388] | 244,38 |
| Letture completate | op/s | 84,10 → 193,79 | 2.377× [2.241, 2.391] | 82,81 → 189,50 | 2.148× [2.095, 2.577] | 250,57 |
| Lettura completata · frequenza di servizio | op/s | 57.142,76 → 51.415,95 | 0.911× [0.753, 0.921] | 40.909,89 → 41.825,42 | 1.092× [0.710, 1.209] | 158.678,21 |
| Preparazione | ms | 29,503 → 30,192 | 1.048× [0.917, 1.069] | 51,137 → 45,956 | 0.951× [0.899, 1.031] | 21,149 |
| Durata totale del carico | ms | 380,491 → 165,125 | 0.421× [0.418, 0.446] | 386,416 → 168,865 | 0.466× [0.388, 0.477] | 127,711 |
| Scritture completate | op/s | 84,10 → 193,79 | 2.377× [2.241, 2.391] | 82,81 → 189,50 | 2.148× [2.095, 2.577] | 250,57 |
| Scrittura completata · frequenza di servizio | op/s | 84,11 → 193,87 | 2.378× [2.241, 2.391] | 82,83 → 189,58 | 2.149× [2.096, 2.577] | 250,74 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Lettura completata · P50 | µs | 13,604 → 13,729 | 1.009× [0.974, 1.154] | 22,063 → 22,354 | 1.013× [0.839, 1.376] | 4,792 |
| Lettura completata · P95 | µs | 77,250 → 94,375 | 1.154× [1.035, 2.487] | 109,541 → 97,875 | 0.798× [0.774, 1.353] | 11,375 |
| Lettura completata · minimo dei campioni | µs | 1,125 → 1,208 | 1.000× [0.966, 1.259] | 1,041 → 1,083 | 1.040× [0.858, 1.360] | 4,333 |
| Lettura completata · massimo dei campioni | µs | 206,334 → 265,041 | 1.231× [1.163, 1.518] | 273 → 267,458 | 0.838× [0.748, 1.504] | 30,917 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,944 → 4,038 | 0.336× [0.327, 0.339] | 11,977 → 4,046 | 0.367× [0.329, 0.395] | 3,992 |
| Scrittura completata · P95 | ms | 13,128 → 15,975 | 1.195× [1.165, 1.217] | 13,005 → 15,750 | 1.152× [0.994, 1.333] | 4,059 |
| Scrittura completata · minimo dei campioni | ms | 10,007 → 2,962 | 0.276× [0.273, 0.296] | 9,876 → 2,993 | 0.303× [0.263, 0.369] | 3,059 |
| Scrittura completata · massimo dei campioni | ms | 14,931 → 15,987 | 1.142× [0.843, 1.148] | 14,941 → 17,003 | 1.144× [1.067, 1.307] | 8,652 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| File principale | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| Picco RSS | MiB | 10,188 → 10,219 | 1.008× [1.002, 1.023] | 10,484 → 10,656 | 1.016× [1.009, 1.103] | 7 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 0,841 | 0.716× [0.716, 0.716] | 0,943 → 0,688 | 0.730× [0.730, 0.730] | 3,645 |
| Potenza media attribuita | W | 0,0265 → 0,0329 | 1.243× [0.787, 2.649] | 0,0222 → 0,0368 | 1.657× [0.886, 5.255] | 0,0112 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 459 → 206 | 0.451× [0.413, 0.476] | 447 → 203 | 0.467× [0.454, 0.475] | 143 |
| CPU di sistema | ms | 16,662 → 11,951 | 0.717× [0.403, 0.957] | 17,648 → 10,841 | 0.614× [0.304, 1.203] | 5,276 |
| CPU totale | ms | 24,975 → 21,169 | 0.848× [0.486, 1.103] | 27,808 → 19,746 | 0.710× [0.367, 1.266] | 6,110 |
| CPU utente | ms | 8,313 → 9,218 | 1.109× [0.666, 1.379] | 10,160 → 8,905 | 0.876× [0.478, 1.403] | 0,834 |
| Occupazione CPU del processo | % | 6,36 → 12,61 | 2.015× [1.162, 2.472] | 7,86 → 11,69 | 1.488× [0.945, 2.718] | 4,78 |
| RSS corrente a fine telemetria | MiB | 10,016 → 10,047 | 1.008× [1.002, 1.024] | 10,312 → 10,484 | 1.017× [1.009, 1.104] | 6,953 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,155 → 22,521 | 1.912× [1.802, 1.922] | 11,969 → 22,022 | 1.727× [1.685, 2.072] | 3,456 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 10,405 → 5,529 | 0.523× [0.351, 1.108] | 7,866 → 6,223 | 0.791× [0.413, 2.039] | 1,436 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 59 → 60 | 1.017× [0.949, 1.176] | 62 → 60 | 0.968× [0.781, 1.245] | 5 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,188 → 10,219 | 1.008× [1.002, 1.023] | 10,484 → 10,656 | 1.016× [1.009, 1.103] | 7 |
| Intervallo wall della telemetria | ms | 380,491 → 165,125 | 0.421× [0.418, 0.446] | 386,416 → 168,865 | 0.466× [0.388, 0.477] | 127,711 |

### Client concorrenti, letture e scritture — 10.000 righe, 4 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 12,234 | — | 0 → 13,347 | — | 7,123 |
| Operazioni completate (totale) | op/s | 330,22 → 735,78 | 2.130× [1.969, 2.329] | 322,12 → 695,55 | 2.136× [2.116, 2.172] | 1.015,16 |
| Operazioni completate, checkpoint finale incluso | op/s | 330,22 → 686,04 | 2.008× [1.836, 2.175] | 322,12 → 652,05 | 1.991× [1.990, 2.024] | 953,79 |
| Scritture completate, checkpoint finale incluso | op/s | 82,56 → 171,51 | 2.008× [1.836, 2.175] | 80,53 → 163,01 | 1.991× [1.990, 2.024] | 238,45 |
| Letture completate | op/s | 247,67 → 551,84 | 2.130× [1.969, 2.329] | 241,59 → 521,66 | 2.136× [2.116, 2.172] | 761,37 |
| Lettura completata · frequenza di servizio | op/s | 52.003,15 → 48.345,40 | 0.989× [0.915, 0.998] | 32.487,27 → 27.647,78 | 1.017× [0.789, 1.218] | 89.132,93 |
| Preparazione | ms | 31,152 → 39,406 | 1.121× [1.100, 1.418] | 58,942 → 62,294 | 1.057× [0.891, 1.175] | 31,078 |
| Durata totale del carico | ms | 387,620 → 173,964 | 0.470× [0.429, 0.508] | 397,367 → 184,028 | 0.468× [0.460, 0.473] | 126,089 |
| Scritture completate | op/s | 82,56 → 183,95 | 2.130× [1.969, 2.329] | 80,53 → 173,89 | 2.136× [2.116, 2.172] | 253,79 |
| Scrittura completata · frequenza di servizio | op/s | 82,58 → 184,09 | 2.130× [1.970, 2.330] | 80,55 → 173,98 | 2.137× [2.117, 2.172] | 253,90 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 96 → 96 | 1.000× [1.000, 1.000] | 96 → 96 | 1.000× [1.000, 1.000] | 96 |
| Lettura completata · P50 | µs | 13,812 → 13,896 | 1.006× [0.969, 1.006] | 25,812 → 30,854 | 1.013× [0.860, 1.406] | 9,021 |
| Lettura completata · P95 | µs | 88,083 → 104,500 | 1.112× [1.038, 1.186] | 142,916 → 148,917 | 0.929× [0.801, 1.325] | 27,208 |
| Lettura completata · minimo dei campioni | µs | 1 → 1,458 | 1.188× [1.041, 1.458] | 1,125 → 1,417 | 1.031× [1.000, 1.459] | 3,041 |
| Lettura completata · massimo dei campioni | µs | 248,334 → 275,667 | 1.110× [1.080, 1.175] | 345,083 → 395,584 | 0.912× [0.827, 1.146] | 43,833 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 12,000 → 4,464 | 0.406× [0.319, 0.444] | 12,484 → 4,954 | 0.399× [0.381, 0.413] | 3,990 |
| Scrittura completata · P95 | ms | 13,013 → 16,083 | 1.239× [1.147, 1.307] | 14,003 → 17,006 | 1.215× [1.213, 1.276] | 4,952 |
| Scrittura completata · minimo dei campioni | ms | 10,111 → 3,098 | 0.294× [0.282, 0.311] | 10,901 → 3,032 | 0.277× [0.276, 0.320] | 2,972 |
| Scrittura completata · massimo dei campioni | ms | 13,113 → 17,034 | 1.303× [1.142, 1.406] | 14,006 → 17,144 | 1.223× [1.213, 1.360] | 8,022 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| File principale | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| Picco RSS | MiB | 10,344 → 10,375 | 1.003× [1.000, 1.006] | 10,891 → 11,125 | 1.022× [1.017, 1.104] | 7,297 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 0,841 | 0.716× [0.716, 0.716] | 0,943 → 0,688 | 0.730× [0.730, 0.730] | 3,645 |
| Potenza media attribuita | W | 0,0247 → 0,0463 | 2.202× [0.937, 2.934] | 0,0147 → 0,0350 | 2.379× [0.994, 2.684] | 0,0209 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 467 → 227 | 0.490× [0.477, 0.502] | 449 → 223 | 0.494× [0.463, 0.499] | 201 |
| CPU di sistema | ms | 19,335 → 12,216 | 0.536× [0.490, 0.860] | 25,880 → 15,326 | 0.582× [0.555, 0.892] | 6,166 |
| CPU totale | ms | 29,648 → 20,624 | 0.604× [0.550, 0.987] | 40,074 → 26,710 | 0.649× [0.634, 1.021] | 7,477 |
| CPU utente | ms | 10,313 → 8,408 | 0.731× [0.667, 1.283] | 14,194 → 11,384 | 0.779× [0.767, 1.253] | 1,311 |
| Occupazione CPU del processo | % | 7,65 → 11,93 | 1.286× [1.280, 1.944] | 10,03 → 14,60 | 1.408× [1.354, 2.160] | 5,97 |
| RSS corrente a fine telemetria | MiB | 10,109 → 10,172 | 1.006× [0.991, 1.014] | 10,688 → 10,844 | 1.027× [1.010, 1.095] | 7,203 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 11,932 → 21,377 | 1.712× [1.583, 1.873] | 11,639 → 20,208 | 1.717× [1.702, 1.746] | 3,501 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,535 → 8,009 | 1.034× [0.476, 1.259] | 5,878 → 6,463 | 1.114× [0.470, 1.236] | 2,640 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 74 → 72 | 1.014× [0.843, 1.081] | 97 → 88 | 0.907× [0.843, 1.071] | 12 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,344 → 10,375 | 1.003× [1.000, 1.006] | 10,891 → 11,125 | 1.022× [1.017, 1.104] | 7,297 |
| Intervallo wall della telemetria | ms | 387,620 → 173,964 | 0.470× [0.429, 0.508] | 397,367 → 184,028 | 0.468× [0.460, 0.473] | 126,089 |

### Client concorrenti, letture e scritture — 10.000 righe, 8 partecipanti, 32 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 11,747 | — | 0 → 10,582 | — | 6,019 |
| Operazioni completate (totale) | op/s | 688,96 → 1.415,75 | 2.216× [1.926, 2.221] | 656,79 → 1.447,35 | 2.204× [1.966, 2.220] | 2.007,58 |
| Operazioni completate, checkpoint finale incluso | op/s | 688,96 → 1.329,39 | 2.081× [1.810, 2.087] | 656,79 → 1.369,89 | 2.077× [1.842, 2.086] | 1.860,92 |
| Scritture completate, checkpoint finale incluso | op/s | 86,12 → 166,17 | 2.081× [1.810, 2.087] | 82,10 → 171,24 | 2.077× [1.842, 2.086] | 232,62 |
| Letture completate | op/s | 602,84 → 1.238,78 | 2.216× [1.926, 2.221] | 574,69 → 1.266,43 | 2.204× [1.966, 2.220] | 1.756,64 |
| Lettura completata · frequenza di servizio | op/s | 29.599,26 → 28.912,24 | 0.973× [0.834, 1.006] | 21.165,78 → 21.382,03 | 1.010× [0.947, 1.065] | 42.773,34 |
| Preparazione | ms | 31,285 → 36,562 | 0.958× [0.900, 1.310] | 55,879 → 50,931 | 0.978× [0.911, 1.053] | 22,676 |
| Durata totale del carico | ms | 371,572 → 180,823 | 0.451× [0.450, 0.519] | 389,776 → 176,875 | 0.454× [0.450, 0.509] | 127,516 |
| Scritture completate | op/s | 86,12 → 176,97 | 2.216× [1.926, 2.221] | 82,10 → 180,92 | 2.204× [1.966, 2.220] | 250,95 |
| Scrittura completata · frequenza di servizio | op/s | 86,15 → 177,11 | 2.217× [1.926, 2.222] | 82,13 → 181,07 | 2.205× [1.967, 2.222] | 251,22 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 224 → 224 | 1.000× [1.000, 1.000] | 224 → 224 | 1.000× [1.000, 1.000] | 224 |
| Lettura completata · P50 | µs | 20,792 → 21,458 | 1.032× [0.983, 1.136] | 29,854 → 29,480 | 0.987× [0.870, 1.075] | 12,104 |
| Lettura completata · P95 | µs | 127,667 → 128,625 | 1.054× [0.783, 1.182] | 218,500 → 228,208 | 0.963× [0.704, 1.348] | 73,958 |
| Lettura completata · P99 | µs | 286,583 → 283,792 | 0.975× [0.867, 1.179] | 505,250 → 486,750 | 1.045× [0.941, 1.072] | 140,875 |
| Lettura completata · minimo dei campioni | µs | 1,333 → 1,291 | 0.972× [0.938, 1.107] | 1,417 → 1,500 | 1.175× [0.794, 1.333] | 2,625 |
| Lettura completata · massimo dei campioni | µs | 331,958 → 355,959 | 0.994× [0.936, 1.201] | 520,875 → 617,083 | 1.209× [0.755, 1.322] | 162,500 |
| Scrittura completata · numero campioni | unità | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |
| Scrittura completata · P50 | ms | 11,975 → 4,851 | 0.376× [0.369, 0.411] | 12,008 → 4,105 | 0.391× [0.342, 0.418] | 3,942 |
| Scrittura completata · P95 | ms | 14,828 → 16,021 | 1.080× [1.010, 1.352] | 13,873 → 16,151 | 1.163× [1.074, 1.219] | 6,082 |
| Scrittura completata · minimo dei campioni | ms | 10,018 → 3,087 | 0.308× [0.296, 0.312] | 10,923 → 3,033 | 0.292× [0.278, 0.331] | 2,988 |
| Scrittura completata · massimo dei campioni | ms | 15,083 → 16,994 | 1.064× [0.894, 1.316] | 13,892 → 18,969 | 1.365× [1.160, 1.435] | 9,404 |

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
| Spazio allocato dal filesystem | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| File principale | MiB | 3,938 → 4,422 | 1.123× [1.123, 1.123] | 4,906 → 5,406 | 1.102× [1.102, 1.102] | 0,121 |
| Picco RSS | MiB | 10,953 → 11 | 1.006× [1.000, 1.009] | 12,188 → 12,203 | 1.001× [0.996, 1.013] | 7,812 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,175 → 0,841 | 0.716× [0.716, 0.716] | 0,943 → 0,688 | 0.730× [0.730, 0.730] | 3,645 |
| Potenza media attribuita | W | 0,0246 → 0,0487 | 1.768× [1.330, 2.001] | 0,0238 → 0,0491 | 1.581× [1.349, 2.298] | 0,0343 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 571 → 344 | 0.618× [0.588, 0.636] | 564 → 329 | 0.583× [0.556, 0.633] | 361 |
| CPU di sistema | ms | 21,508 → 16,568 | 0.801× [0.689, 0.848] | 25,829 → 17,143 | 0.799× [0.590, 0.839] | 9,338 |
| CPU totale | ms | 35,059 → 29,470 | 0.865× [0.786, 0.917] | 42,502 → 30,645 | 0.906× [0.652, 0.912] | 11,843 |
| CPU utente | ms | 13,462 → 12,351 | 0.958× [0.893, 1.109] | 16,673 → 13,502 | 1.025× [0.752, 1.058] | 2,505 |
| Occupazione CPU del processo | % | 9,36 → 16,30 | 1.742× [1.666, 2.036] | 10,81 → 17,33 | 1.792× [1.437, 2.012] | 9,15 |
| RSS corrente a fine telemetria | MiB | 10,344 → 10,438 | 1.009× [1.000, 1.012] | 11,531 → 11,594 | 1.011× [1.003, 1.016] | 7,656 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 4,625 → 3,719 | 0.804× [0.804, 0.804] | 0,441 |
| Velocità di scrittura attribuita | MiB/s | 12,447 → 20,566 | 1.782× [1.549, 1.786] | 11,866 → 21,025 | 1.772× [1.581, 1.785] | 3,462 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,842 → 8,390 | 0.798× [0.599, 1.039] | 9,361 → 8,676 | 0.805× [0.608, 1.043] | 4,376 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 122 → 122 | 1.025× [0.959, 1.041] | 178 → 170 | 1.030× [0.927, 1.034] | 24 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,953 → 11 | 1.006× [1.000, 1.009] | 12,188 → 12,203 | 1.001× [0.996, 1.013] | 7,812 |
| Intervallo wall della telemetria | ms | 371,572 → 180,823 | 0.451× [0.450, 0.519] | 389,776 → 176,875 | 0.454× [0.450, 0.509] | 127,516 |

### Client concorrenti, letture e scritture — 1.000 righe, 2 partecipanti, 128 tentativi per client (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 11,446 | — | 0 → 11,524 | — | 4,513 |
| Operazioni completate (totale) | op/s | 168,03 → 344,65 | 2.035× [2.003, 2.171] | 166,59 → 334,69 | 1.996× [1.958, 2.147] | 510,33 |
| Operazioni completate, checkpoint finale incluso | op/s | 168,03 → 338,96 | 2.004× [1.970, 2.139] | 166,59 → 329,72 | 1.967× [1.929, 2.113] | 505,78 |
| Scritture completate, checkpoint finale incluso | op/s | 84,02 → 169,48 | 2.004× [1.970, 2.139] | 83,30 → 164,86 | 1.967× [1.929, 2.113] | 252,89 |
| Letture completate | op/s | 84,02 → 172,32 | 2.035× [2.003, 2.171] | 83,30 → 167,34 | 1.996× [1.958, 2.147] | 255,16 |
| Lettura completata · frequenza di servizio | op/s | 83.657,56 → 91.751,08 | 1.026× [0.966, 1.318] | 48.425,95 → 55.972,41 | 1.156× [0.953, 1.163] | 173.254,39 |
| Preparazione | ms | 24,178 → 24,098 | 0.997× [0.958, 1.019] | 38,364 → 33,250 | 0.867× [0.849, 0.906] | 15,558 |
| Durata totale del carico | s | 1,523 → 0,743 | 0.491× [0.461, 0.499] | 1,537 → 0,765 | 0.501× [0.466, 0.511] | 0,502 |
| Scritture completate | op/s | 84,02 → 172,32 | 2.035× [2.003, 2.171] | 83,30 → 167,34 | 1.996× [1.958, 2.147] | 255,16 |
| Scrittura completata · frequenza di servizio | op/s | 84,02 → 172,35 | 2.035× [2.003, 2.171] | 83,30 → 167,38 | 1.996× [1.959, 2.147] | 255,21 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Lettura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Lettura completata · P50 | µs | 14,021 → 12,771 | 0.911× [0.718, 1.020] | 29,250 → 25,167 | 0.860× [0.839, 1.360] | 5,166 |
| Lettura completata · P95 | µs | 20,667 → 17,750 | 0.848× [0.677, 1.098] | 35,292 → 31,292 | 0.898× [0.836, 0.916] | 8,166 |
| Lettura completata · P99 | µs | 53,292 → 101,917 | 1.492× [1.074, 2.401] | 150,959 → 135,333 | 0.896× [0.868, 0.913] | 12,625 |
| Lettura completata · minimo dei campioni | µs | 1,333 → 1,083 | 0.918× [0.656, 1.000] | 1,333 → 1,167 | 0.875× [0.862, 0.941] | 4,459 |
| Lettura completata · massimo dei campioni | µs | 261,041 → 276,875 | 1.106× [0.879, 1.262] | 392,875 → 348,500 | 0.817× [0.814, 0.917] | 38,041 |
| Scrittura completata · numero campioni | unità | 128 → 128 | 1.000× [1.000, 1.000] | 128 → 128 | 1.000× [1.000, 1.000] | 128 |
| Scrittura completata · P50 | ms | 11,927 → 4,883 | 0.410× [0.342, 0.414] | 12,005 → 4,876 | 0.406× [0.335, 0.415] | 3,994 |
| Scrittura completata · P95 | ms | 13,035 → 16,001 | 1.227× [1.139, 1.240] | 13,036 → 16,094 | 1.237× [1.228, 1.244] | 4,033 |
| Scrittura completata · P99 | ms | 17,550 → 16,894 | 0.963× [0.896, 1.211] | 14,099 → 17,014 | 1.304× [1.139, 1.338] | 4,108 |
| Scrittura completata · minimo dei campioni | ms | 9,953 → 2,993 | 0.301× [0.296, 0.307] | 9,784 → 2,916 | 0.297× [0.295, 0.321] | 2,928 |
| Scrittura completata · massimo dei campioni | ms | 19,054 → 17,008 | 0.893× [0.678, 0.949] | 18,933 → 17,014 | 1.008× [0.851, 1.214] | 8,565 |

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
| Spazio allocato dal filesystem | MiB | 12,953 → 14,250 | 1.100× [1.092, 1.108] | 12,797 → 14,484 | 1.132× [1.116, 1.132] | 0,020 |
| File principale | MiB | 12,266 → 14,250 | 1.162× [1.162, 1.162] | 12,484 → 14,484 | 1.160× [1.160, 1.160] | 0,020 |
| Picco RSS | MiB | 8,953 → 8,984 | 1.003× [1.002, 1.005] | 9,266 → 9,312 | 1.003× [1.002, 1.007] | 6,875 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,508 → 1,235 | 0.819× [0.819, 0.819] | 1,482 → 1,215 | 0.820× [0.820, 0.820] | 89,800 |
| Potenza media attribuita | W | 0,0167 → 0,0303 | 1.813× [0.981, 2.342] | 0,0164 → 0,0245 | 1.317× [0.957, 3.349] | 0,0081 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.778 → 848 | 0.486× [0.455, 0.492] | 1.757 → 853 | 0.489× [0.480, 0.489] | 589 |
| CPU di sistema | ms | 86,383 → 56,258 | 0.645× [0.607, 0.777] | 85,381 → 61,066 | 0.715× [0.501, 0.857] | 28,735 |
| CPU totale | ms | 127,618 → 92,437 | 0.739× [0.667, 0.893] | 129,711 → 106,315 | 0.820× [0.572, 0.948] | 32,237 |
| CPU utente | ms | 42,740 → 38,863 | 0.909× [0.788, 1.135] | 44,330 → 44,784 | 1.021× [0.700, 1.137] | 3,502 |
| Occupazione CPU del processo | % | 8,38 → 13,04 | 1.481× [1.448, 1.817] | 8,66 → 13,90 | 1.605× [1.227, 1.893] | 6,53 |
| RSS corrente a fine telemetria | MiB | 8,781 → 8,812 | 1.004× [1.002, 1.005] | 9,094 → 9,141 | 1.003× [1.002, 1.007] | 6,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 18,500 → 17,594 | 0.951× [0.951, 0.951] | 18,500 → 17,594 | 0.951× [0.951, 0.951] | 1,754 |
| Velocità di scrittura attribuita | MiB/s | 12,143 → 23,686 | 1.935× [1.905, 2.064] | 12,039 → 23,002 | 1.898× [1.862, 2.042] | 3,496 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 24,870 → 22,509 | 0.905× [0.482, 1.079] | 24,601 → 18,878 | 0.673× [0.480, 1.560] | 3,958 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 65 → 67 | 1.015× [1.000, 1.031] | 69 → 67 | 0.971× [0.930, 1.029] | 6 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 8,953 → 8,984 | 1.003× [1.002, 1.005] | 9,266 → 9,312 | 1.003× [1.002, 1.007] | 6,875 |
| Intervallo wall della telemetria | s | 1,523 → 0,743 | 0.491× [0.461, 0.499] | 1,537 → 0,765 | 0.501× [0.466, 0.511] | 0,502 |

### Scala e persistenza — 1.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 12,160 → 17,625 | 1.413× [1.233, 1.516] | 12,622 → 16,677 | 1.417× [1.316, 1.471] | 8,540 |
| Commit | ms | 12,160 → 17,625 | 1.413× [1.233, 1.516] | 12,622 → 16,677 | 1.417× [1.316, 1.471] | 4,482 |
| Caricamento con tutte le fasi previste | ms | 14,150 → 18,970 | 1.341× [1.205, 1.397] | 26,989 → 32,956 | 1.221× [1.218, 1.227] | 9,053 |
| Righe, tutte le fasi previste | righe/s | 70.669,1 → 52.713,7 | 0.746× [0.716, 0.830] | 37.051,5 → 30.343,4 | 0.819× [0.815, 0.821] | 110.462,1 |
| Consolidamento | ms | — | — | 12,972 → 13,926 | 1.080× [1.000, 1.150] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 357.142,86 → 380.981,41 | 1.067× [0.989, 1.113] | 388.319,35 → 392.126,11 | 1.010× [0.956, 1.252] | 258.638,53 |
| Caricamento durevole | ms | 14,150 → 18,970 | 1.341× [1.205, 1.397] | 13,982 → 18,042 | 1.371× [1.280, 1.427] | 9,053 |
| Righe durevoli | righe/s | 70.669,1 → 52.713,7 | 0.746× [0.716, 0.830] | 71.518,8 → 55.427,1 | 0.729× [0.701, 0.781] | 110.462,1 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 46.493,46 → 50.441,36 | 1.060× [0.862, 1.085] | 52.083,33 → 53.144,00 | 1.028× [1.020, 1.235] | 55.095,81 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 360.360,36 → 339.951,05 | 0.953× [0.943, 1.806] | 373.859,73 → 366.972,48 | 0.951× [0.941, 1.190] | 28.797,86 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 175.180,44 → 198.011,96 | 1.130× [1.039, 1.194] | 180.186,67 → 187.504,69 | 0.971× [0.833, 1.255] | 7.698,23 |
| Caricamento SQL | ms | 1,674 → 1,413 | 0.804× [0.690, 0.979] | 1,383 → 1,362 | 0.985× [0.973, 1.006] | 0,520 |
| Righe caricate | righe/s | 597.208,2 → 707.568,4 | 1.244× [1.021, 1.449] | 723.240,5 → 734.169,1 | 1.015× [0.994, 1.028] | 1.924.620,3 |
| Apertura e DDL | ms | 19,908 → 13,249 | 0.674× [0.594, 0.723] | 18,422 → 11,730 | 0.662× [0.573, 0.715] | 9,642 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 483.886,58 → 441.189,45 | 0.908× [0.586, 1.136] | 506.277,85 → 376.194,42 | 0.812× [0.743, 1.031] | 223.463,69 |
| Riapertura | µs | 234,375 → 220,542 | 0.918× [0.597, 0.941] | 229,041 → 213,584 | 0.992× [0.930, 1.029] | 667 |
| Transazione con rollback | µs | 40,959 → 35,959 | 0.878× [0.811, 0.895] | 34,959 → 36,458 | 1.042× [0.989, 1.157] | 13,500 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 87.275,27 → 79.789,36 | 1.009× [0.822, 1.082] | 83.388,93 → 93.311,44 | 1.124× [1.041, 1.142] | 33.361,13 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 67,833 → 74,917 | 0.997× [0.618, 1.281] | 57,958 → 72,958 | 1.284× [1.146, 1.559] | 14,375 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,084 → 1,083 | 1.000× [0.928, 1.153] | 1,083 → 1,083 | 1.001× [0.862, 1.083] | 3,542 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 1 | 1.095× [1.000, 1.200] | 0,917 → 0,875 | 1.046× [0.808, 1.050] | 3,167 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,083 → 8,750 | 1.006× [0.817, 1.083] | 8,542 → 8,416 | 0.985× [0.811, 1.055] | 5,125 |
| Equi-JOIN · prima chiamata | µs | 72,334 → 84,166 | 1.164× [1.002, 1.213] | 59,875 → 77,417 | 1.293× [1.066, 1.375] | 33,833 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 17,208 → 16,958 | 1.038× [0.889, 1.060] | 15,333 → 15,917 | 1.011× [0.640, 1.095] | 16,750 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,875 → 14,083 | 1.070× [0.967, 1.083] | 13,084 → 13,833 | 1.042× [0.802, 1.057] | 15,458 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 37,292 → 33,584 | 1.006× [0.724, 1.307] | 31,584 → 33,750 | 1.076× [0.937, 1.108] | 25,125 |
| SUM filtrata · prima chiamata | µs | 109,416 → 107 | 0.978× [0.853, 1.104] | 124,125 → 130,542 | 1.052× [0.902, 1.053] | 43,834 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,833 → 1,916 | 1.045× [1.000, 1.217] | 1,708 → 1,750 | 1.049× [0.816, 1.050] | 34,542 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,625 → 1,708 | 1.055× [1.051, 1.186] | 1,500 → 1,583 | 1.088× [0.844, 1.111] | 33,916 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,625 → 7,167 | 1.049× [0.281, 1.082] | 6,500 → 6,792 | 1.026× [0.853, 1.064] | 36,167 |
| GROUP BY COUNT · prima chiamata | µs | 208,417 → 206,458 | 0.995× [0.991, 1.012] | 231,625 → 232,583 | 0.985× [0.859, 1.032] | 149,208 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | µs | 6,250 → 3,833 | 0.855× [0.547, 1.164] | 4,125 → 5,375 | 1.276× [1.264, 1.303] | 128,709 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 3,250 → 3 | 1.050× [0.923, 1.059] | 2,791 → 3,083 | 1.092× [0.961, 1.149] | 126,750 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 9,417 → 8,500 | 0.858× [0.714, 1.052] | 10,208 → 8,666 | 0.841× [0.632, 1.310] | 137,459 |
| Ricerca puntuale · prima chiamata | µs | 41,292 → 44,500 | 1.078× [0.829, 1.100] | 67,333 → 74,208 | 1.102× [0.904, 1.127] | 8,625 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,375 → 1,417 | 1.031× [0.969, 1.115] | 1,250 → 1,542 | 1.034× [1.000, 1.413] | 4,250 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,333 → 1,333 | 1.000× [0.966, 1.031] | 1,125 → 1,125 | 0.963× [0.844, 1.074] | 3,958 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,541 → 5,417 | 1.184× [0.743, 1.486] | 4,792 → 5,583 | 1.130× [0.717, 1.455] | 5,250 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 57,750 → 57,709 | 0.965× [0.929, 0.999] | 82,125 → 90,375 | 1.070× [0.864, 1.221] | 36,583 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 11,583 → 10,542 | 0.910× [0.823, 0.945] | 10,083 → 9 | 0.915× [0.868, 0.964] | 29,875 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 9,333 → 9,166 | 0.982× [0.807, 1.137] | 8,875 → 7,958 | 0.905× [0.822, 0.925] | 26,583 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 14,416 → 20,416 | 1.321× [1.067, 1.606] | 16,042 → 16,792 | 1.034× [0.972, 1.066] | 33,791 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 560 | 1.029× [1.029, 1.029] | 20 |
| Picco RSS, commit | MiB | 8,094 → 8,031 | 0.992× [0.990, 0.996] | 8,062 → 8,016 | 0.996× [0.988, 0.998] | 6,672 |
| Picco RSS, consolidamento | MiB | — | — | 8,250 → 8,234 | 1.002× [0.992, 1.002] | — |
| Picco RSS, caricamento sql | MiB | 7,484 → 7,453 | 0.998× [0.996, 0.998] | 7,469 → 7,484 | 1.002× [0.998, 1.004] | 6,672 |
| File principale | KiB | 320 → 320 | 1.000× [1.000, 1.000] | 544 → 560 | 1.029× [1.029, 1.029] | 20 |
| File principale per riga | B/riga | 327,68 → 327,68 | 1.000× [1.000, 1.000] | 557,06 → 573,44 | 1.029× [1.029, 1.029] | 20,48 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,516 | 0.993× [0.993, 0.993] | 6,562 → 6,516 | 0.993× [0.993, 0.993] | 6,547 |
| Picco RSS | MiB | 9 → 8,938 | 0.993× [0.991, 1.002] | 9,156 → 9,172 | 1.003× [0.987, 1.007] | 6,922 |
| Picco RSS, riapertura | MiB | 9 → 8,938 | 0.993× [0.991, 1.002] | 9,156 → 9,172 | 1.003× [0.988, 1.007] | 6,922 |
| Picco RSS, transazione con rollback | MiB | 8,938 → 8,922 | 1.002× [0.995, 1.002] | 9,109 → 9,156 | 1.005× [0.990, 1.010] | 6,906 |
| RSS corrente | MiB | 9 → 8,938 | 0.993× [0.991, 1.002] | 9,156 → 9,172 | 1.003× [0.987, 1.007] | 6,922 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,475 → 1,525 | 1.034× [1.034, 1.034] | 1,500 → 1,500 | 1.000× [1.000, 1.000] | 7,200 |
| Scrittura attribuita per byte di payload logico SQL | × | 20,139 → 20,821 | 1.034× [1.034, 1.034] | 34,816 → 35,840 | 1.029× [1.029, 1.029] | 6,144 |
| Potenza media attribuita | W | 0,2747 → 0,2849 | 1.072× [1.028, 1.433] | 0,2394 → 0,2416 | 1.009× [0.982, 1.073] | 0,4845 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 34 → 32 | 0.941× [0.833, 1.000] | 46 → 47 | 1.022× [0.979, 1.043] | 21 |
| CPU totale per riga logica del carico | ns/riga | 5.727 → 5.331 | 0.885× [0.753, 0.977] | 6.611 → 6.767 | 1.023× [1.016, 1.024] | 4.661 |
| CPU di sistema | ms | 3,870 → 3,452 | 0.860× [0.713, 0.954] | 4,294 → 4,376 | 1.019× [1.007, 1.036] | 2,360 |
| CPU totale | ms | 5,727 → 5,331 | 0.885× [0.753, 0.977] | 6,611 → 6,767 | 1.023× [1.016, 1.024] | 4,661 |
| CPU utente | ms | 1,857 → 1,879 | 0.939× [0.836, 1.022] | 2,317 → 2,391 | 1.032× [1.000, 1.033] | 2,302 |
| Occupazione CPU del processo | % | 16,64 → 16,88 | 0.930× [0.818, 1.055] | 14,14 → 15,02 | 1.015× [1.011, 1.086] | 22,08 |
| RSS corrente a fine telemetria | MiB | 9 → 8,938 | 0.993× [0.991, 1.002] | 9,156 → 9,172 | 1.003× [0.987, 1.007] | 6,906 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | KiB | 472 → 488 | 1.034× [1.034, 1.034] | 816 → 840 | 1.029× [1.029, 1.029] | 144 |
| Velocità di scrittura attribuita | MiB/s | 13,089 → 14,306 | 1.116× [1.085, 1.123] | 16,924 → 17,826 | 1.029× [1.017, 1.092] | 6,665 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 9,576 → 9,490 | 0.993× [0.979, 1.319] | 11,007 → 11,116 | 1.010× [0.993, 1.011] | 10,403 |
| Energia attribuita per riga logica del carico | nJ/riga | 9.575,81 → 9.490,33 | 0.993× [0.979, 1.319] | 11.006,94 → 11.116,43 | 1.010× [0.993, 1.011] | 10.403,28 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 232 → 228 | 0.983× [0.979, 1.004] | 242 → 243 | 1.008× [0.968, 1.017] | 104 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 9 → 8,938 | 0.993× [0.991, 1.002] | 9,156 → 9,172 | 1.003× [0.987, 1.007] | 6,922 |
| Intervallo wall della telemetria | ms | 35,217 → 33,312 | 0.927× [0.920, 0.952] | 47,085 → 46,019 | 1.001× [0.942, 1.012] | 21,098 |

### Scala e persistenza — 10.000 righe × 3 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 13,980 → 20,553 | 1.491× [1.299, 1.502] | 15,723 → 21,264 | 1.336× [1.127, 1.431] | 9,146 |
| Commit | ms | 13,980 → 20,553 | 1.491× [1.299, 1.502] | 15,723 → 21,264 | 1.336× [1.127, 1.431] | 4,112 |
| Caricamento con tutte le fasi previste | ms | 17,412 → 23,955 | 1.394× [1.241, 1.431] | 37,316 → 41,817 | 1.121× [0.964, 1.172] | 13,874 |
| Righe, tutte le fasi previste | righe/s | 574.322,0 → 417.456,7 | 0.718× [0.699, 0.806] | 267.980,4 → 239.137,4 | 0.892× [0.853, 1.037] | 720.757,5 |
| Consolidamento | ms | — | — | 18,041 → 17,015 | 0.899× [0.828, 1.053] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 408.129,95 → 370.397,81 | 0.918× [0.886, 1.000] | 412.371,13 → 381.010,44 | 0.918× [0.914, 0.974] | 213.146,90 |
| Caricamento durevole | ms | 17,412 → 23,955 | 1.394× [1.241, 1.431] | 19,302 → 24,802 | 1.278× [1.091, 1.350] | 13,874 |
| Righe durevoli | righe/s | 574.322,0 → 417.456,7 | 0.718× [0.699, 0.806] | 518.087,8 → 403.194,0 | 0.782× [0.741, 0.917] | 720.757,5 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 51.501,79 → 50.230,05 | 0.982× [0.919, 1.004] | 53.642,89 → 47.022,09 | 0.877× [0.834, 1.221] | 52.516,04 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 346.812,79 → 317.440,16 | 0.915× [0.903, 0.985] | 352.982,70 → 356.074,63 | 0.979× [0.884, 1.009] | 3.329,17 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 188.679,25 → 198.019,80 | 1.095× [1.002, 1.193] | 202.355,42 → 215.442,95 | 1.002× [0.798, 1.269] | 788,76 |
| Caricamento SQL | ms | 3,432 → 3,573 | 0.998× [0.988, 1.141] | 3,521 → 3,527 | 1.002× [0.935, 1.005] | 4,818 |
| Righe caricate | righe/s | 2.913.859,0 → 2.798.442,7 | 1.002× [0.876, 1.012] | 2.839.867,5 → 2.835.036,1 | 0.998× [0.995, 1.070] | 2.075.334,6 |
| Apertura e DDL | ms | 19,462 → 10,545 | 0.569× [0.516, 0.698] | 21,486 → 12,705 | 0.591× [0.471, 0.657] | 9,321 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 502.008,03 → 510.568,77 | 1.017× [0.991, 1.434] | 330.578,51 → 449.397,81 | 1.189× [1.060, 1.488] | 218.971,71 |
| Riapertura | µs | 227,917 → 220,542 | 0.968× [0.923, 1.049] | 230,834 → 216,833 | 0.949× [0.917, 0.972] | 708,083 |
| Transazione con rollback | µs | 36,917 → 39,834 | 0.963× [0.944, 1.318] | 38,750 → 39,375 | 1.016× [0.832, 1.046] | 30,958 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 90.497,74 → 92.092,90 | 0.981× [0.926, 1.072] | 81.629,99 → 92.592,59 | 1.087× [0.917, 1.134] | 35.429,58 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 58,750 → 80,042 | 1.350× [1.302, 1.388] | 72,375 → 72,042 | 0.995× [0.775, 1.199] | 17,584 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,042 → 1,083 | 1.043× [0.999, 1.080] | 1,125 → 1,041 | 0.963× [0.889, 1.041] | 4,333 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 → 0,917 | 1.048× [0.952, 1.143] | 0,875 → 0,916 | 1.047× [1.000, 1.091] | 3,958 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,209 → 8,791 | 1.106× [0.990, 1.116] | 7,916 → 8,875 | 1.126× [1.051, 1.139] | 6,042 |
| Equi-JOIN · prima chiamata | µs | 57,875 → 78,625 | 1.359× [1.125, 1.363] | 72,208 → 76,875 | 1.065× [0.838, 1.130] | 36,334 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 15,875 → 18,209 | 1.002× [0.942, 1.247] | 14,792 → 16,917 | 1.192× [0.841, 1.245] | 17,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,041 → 13,209 | 1.016× [1.010, 1.134] | 12,875 → 14,375 | 1.117× [0.951, 1.184] | 15,375 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,542 → 32,250 | 1.056× [1.004, 1.152] | 36,125 → 37,458 | 1.063× [0.783, 1.094] | 24,125 |
| SUM filtrata · prima chiamata | µs | 660,583 → 697,125 | 1.051× [1.020, 1.083] | 812,084 → 806,167 | 0.940× [0.911, 1.003] | 311,750 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,750 → 1,833 | 1.023× [1.023, 1.143] | 1,750 → 1,834 | 1.048× [1.000, 1.143] | 299,125 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,625 → 1,542 | 0.950× [0.923, 1.000] | 1,541 → 1,541 | 1.000× [0.973, 1.167] | 297,375 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,291 → 8,334 | 1.143× [1.050, 1.217] | 7,250 → 7,041 | 0.966× [0.841, 1.074] | 305,583 |
| GROUP BY COUNT · prima chiamata | ms | 1,672 → 1,684 | 1.007× [0.983, 1.019] | 1,750 → 1,781 | 1.018× [1.018, 1.031] | 1,378 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,003 | 0.825× [0.792, 1.080] | 0,004 → 0,003 | 0.974× [0.745, 1.726] | 1,265 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.919× [0.848, 1.132] | 0,003 → 0,003 | 1.031× [0.892, 1.048] | 1,262 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 → 0,009 | 0.911× [0.598, 1.192] | 0,009 → 0,010 | 1.172× [0.954, 1.318] | 1,285 |
| Ricerca puntuale · prima chiamata | µs | 39,917 → 45,417 | 1.071× [1.006, 1.171] | 74,042 → 74,417 | 0.958× [0.860, 1.109] | 9,042 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 1,375 → 1,209 | 0.966× [0.879, 1.143] | 1,625 → 1,417 | 1.000× [0.821, 1.097] | 4,292 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,208 → 1,125 | 0.964× [0.897, 1.000] | 1,292 → 1,250 | 1.000× [0.967, 1.000] | 4 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,709 → 4,792 | 1.018× [0.371, 1.092] | 7,667 → 4,791 | 0.622× [0.614, 0.873] | 5,542 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 59,750 → 62,500 | 1.029× [0.900, 1.349] | 94,584 → 93,833 | 0.995× [0.757, 1.026] | 35,084 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 8,625 → 10,542 | 1.265× [1.122, 1.362] | 11,625 → 10,084 | 0.914× [0.702, 1.152] | 27,542 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,167 → 8,125 | 0.990× [0.969, 1.037] | 8,375 → 8,500 | 0.965× [0.825, 1.020] | 25,833 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,958 → 15,917 | 0.912× [0.725, 1.220] | 16,334 → 16,334 | 1.054× [0.987, 1.061] | 31,291 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,969 | 1.008× [1.008, 1.008] | 0,121 |
| Picco RSS, commit | MiB | 9,328 → 9,344 | 1.000× [0.997, 1.002] | 9,266 → 9,312 | 1.005× [1.002, 1.005] | 6,766 |
| Picco RSS, consolidamento | MiB | — | — | 9,484 → 9,547 | 1.007× [1.007, 1.010] | — |
| Picco RSS, caricamento sql | MiB | 7,562 → 7,562 | 1.000× [0.996, 1.002] | 7,547 → 7,547 | 1.000× [1.000, 1.002] | 6,766 |
| File principale | MiB | 0,984 → 0,984 | 1.000× [1.000, 1.000] | 1,953 → 1,969 | 1.008× [1.008, 1.008] | 0,121 |
| File principale per riga | B/riga | 103,22 → 103,22 | 1.000× [1.000, 1.000] | 204,80 → 206,44 | 1.008× [1.008, 1.008] | 12,70 |
| Picco RSS, apertura e ddl | MiB | 6,578 → 6,516 | 0.990× [0.990, 0.993] | 6,578 → 6,516 | 0.990× [0.990, 0.993] | 6,531 |
| Picco RSS | MiB | 10,172 → 10,266 | 1.008× [1.005, 1.009] | 10,422 → 10,516 | 1.009× [1.009, 1.018] | 7,359 |
| Picco RSS, riapertura | MiB | 10,172 → 10,266 | 1.008× [1.005, 1.009] | 10,422 → 10,516 | 1.009× [1.009, 1.018] | 7,281 |
| Picco RSS, transazione con rollback | MiB | 10,156 → 10,250 | 1.008× [1.006, 1.009] | 10,406 → 10,500 | 1.009× [1.008, 1.021] | 7,266 |
| RSS corrente | MiB | 10,172 → 10,266 | 1.008× [1.005, 1.009] | 10,422 → 10,516 | 1.009× [1.009, 1.018] | 7,359 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 2,421 → 2,448 | 1.011× [1.011, 1.011] | 2,484 → 2,484 | 1.000× [1.000, 1.000] | 2,839 |
| Scrittura attribuita per byte di payload logico SQL | × | 10,411 → 10,530 | 1.011× [1.011, 1.011] | 21,197 → 21,367 | 1.008× [1.008, 1.008] | 1,502 |
| Potenza media attribuita | W | 0,3837 → 0,4110 | 1.036× [1.027, 1.071] | 0,3681 → 0,3990 | 1.084× [1.015, 1.266] | 0,8409 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 36 → 36 | 1.028× [0.842, 1.029] | 53 → 51 | 0.962× [0.881, 0.962] | 24 |
| CPU totale per riga logica del carico | ns/riga | 1.192 → 1.257,80 | 1.016× [1.005, 1.059] | 1.826,20 → 1.815,30 | 1.000× [0.963, 1.015] | 1.801,10 |
| CPU di sistema | ms | 4,748 → 5,245 | 1.042× [0.970, 1.105] | 7,383 → 7,267 | 0.970× [0.918, 0.998] | 2,956 |
| CPU totale | ms | 11,920 → 12,578 | 1.016× [1.005, 1.059] | 18,262 → 18,153 | 1.000× [0.963, 1.015] | 18,011 |
| CPU utente | ms | 7,172 → 7,371 | 1.028× [0.997, 1.029] | 10,823 → 10,884 | 1.021× [0.994, 1.026] | 15,121 |
| Occupazione CPU del processo | % | 29,30 → 31,31 | 1.044× [1.036, 1.116] | 29,07 → 31,12 | 1.088× [1.008, 1.213] | 52,66 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,266 | 1.008× [1.005, 1.009] | 10,422 → 10,516 | 1.009× [1.009, 1.018] | 7,344 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2,383 → 2,410 | 1.011× [1.011, 1.011] | 4,852 → 4,891 | 1.008× [1.008, 1.008] | 0,344 |
| Velocità di scrittura attribuita | MiB/s | 58,113 → 61,921 | 1.043× [1.039, 1.066] | 77,323 → 83,851 | 1.081× [1.016, 1.269] | 10,051 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 15,742 → 15,869 | 1.008× [0.996, 1.017] | 23,097 → 23,274 | 1.008× [1.006, 1.011] | 28,817 |
| Energia attribuita per riga logica del carico | nJ/riga | 1.574,22 → 1.586,90 | 1.008× [0.996, 1.017] | 2.309,69 → 2.327,45 | 1.008× [1.006, 1.011] | 2.881,68 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 307 → 313 | 1.016× [1.010, 1.020] | 323 → 329 | 1.019× [1.019, 1.037] | 132 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,266 | 1.008× [1.005, 1.009] | 10,422 → 10,516 | 1.009× [1.009, 1.018] | 7,359 |
| Intervallo wall della telemetria | ms | 41,003 → 38,923 | 0.970× [0.949, 0.973] | 62,744 → 58,325 | 0.933× [0.794, 0.992] | 34,202 |

### Scala e persistenza — 10.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 18,232 → 26,376 | 1.466× [1.316, 1.531] | 19,121 → 27,326 | 1.429× [1.230, 1.729] | 12,233 |
| Commit | ms | 18,232 → 26,376 | 1.466× [1.316, 1.531] | 19,121 → 27,326 | 1.429× [1.230, 1.729] | 7,216 |
| Caricamento con tutte le fasi previste | ms | 48,758 → 57,597 | 1.186× [1.091, 1.206] | 73,790 → 82,725 | 1.122× [1.031, 1.167] | 42,164 |
| Righe, tutte le fasi previste | righe/s | 205.094,5 → 173.619,2 | 0.843× [0.829, 0.917] | 135.519,9 → 120.881,8 | 0.891× [0.857, 0.970] | 237.169,6 |
| Consolidamento | ms | — | — | 22,868 → 23,079 | 0.994× [0.959, 1.009] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 517.277,05 → 550.478,92 | 1.110× [0.987, 1.110] | 547.945,21 → 545.434,71 | 1.009× [0.937, 1.048] | 75.141,64 |
| Caricamento durevole | ms | 48,758 → 57,597 | 1.186× [1.091, 1.206] | 49,736 → 59,647 | 1.201× [1.047, 1.242] | 42,164 |
| Righe durevoli | righe/s | 205.094,5 → 173.619,2 | 0.843× [0.829, 0.917] | 201.059,9 → 167.653,6 | 0.832× [0.805, 0.955] | 237.169,6 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.741,02 → 58.880,33 | 1.265× [1.151, 1.293] | 50.912,35 → 62.047,06 | 1.142× [1.134, 1.228] | 54.694,42 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 358.191,85 → 347.826,09 | 0.954× [0.916, 1.083] | 350.877,19 → 362.502,72 | 1.043× [0.976, 1.115] | 3.143,83 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 199.338,20 → 186.344,66 | 0.930× [0.788, 0.935] | 189.286,39 → 242.907,11 | 1.215× [1.170, 1.283] | 748,88 |
| Caricamento SQL | ms | 30,526 → 30,916 | 1.013× [0.953, 1.017] | 31,220 → 30,617 | 0.981× [0.936, 1.059] | 29,838 |
| Righe caricate | righe/s | 327.585,1 → 323.452,7 | 0.987× [0.983, 1.049] | 320.306,2 → 326.612,8 | 1.020× [0.944, 1.069] | 335.141,2 |
| Apertura e DDL | ms | 19,751 → 12,601 | 0.619× [0.565, 0.709] | 21,673 → 14,008 | 0.655× [0.540, 0.666] | 10,426 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 327.890,35 → 277.762,35 | 0.907× [0.847, 0.986] | 276.518,08 → 279.720,28 | 1.048× [1.012, 1.096] | 47.225,06 |
| Riapertura | µs | 239,541 → 250,625 | 0.985× [0.926, 1.107] | 245,250 → 235,916 | 0.962× [0.959, 0.968] | 751,458 |
| Transazione con rollback | µs | 48,833 → 50,625 | 0.948× [0.912, 1.167] | 43,625 → 47,542 | 1.008× [0.945, 1.090] | 17,416 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.447,79 → 28.777,31 | 0.984× [0.936, 0.997] | 29.426,13 → 29.182,77 | 1.009× [0.992, 1.032] | 7.425,74 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | µs | 82,667 → 83,917 | 1.024× [0.955, 1.203] | 75,042 → 86,083 | 1.129× [1.012, 1.147] | 30,291 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | µs | 1,167 → 1 | 0.857× [0.822, 0.926] | 1,042 → 1,042 | 1.000× [0.999, 1.040] | 12,750 |
| COUNT(*), ripetuta · minimo dei campioni | µs | 1,041 → 0,917 | 0.917× [0.840, 0.921] | 1,041 → 0,875 | 0.881× [0.840, 0.909] | 12,125 |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,875 → 4,875 | 0.957× [0.921, 1.068] | 4,750 → 4,958 | 1.044× [0.957, 1.188] | 15 |
| Equi-JOIN · prima chiamata | µs | 69,250 → 73,292 | 1.058× [0.958, 1.342] | 68,375 → 69,125 | 1.011× [0.987, 1.095] | 36,625 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 19,500 → 13,459 | 0.690× [0.656, 0.866] | 14,083 → 13,375 | 0.950× [0.817, 1.021] | 16,750 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,917 → 12,542 | 0.912× [0.879, 0.952] | 12,834 → 12,667 | 0.981× [0.910, 1.007] | 15,250 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,375 → 28,542 | 0.980× [0.898, 1.005] | 33 → 27,084 | 0.822× [0.795, 0.831] | 21,417 |
| SUM filtrata · prima chiamata | µs | 786,916 → 812,083 | 1.023× [0.996, 1.116] | 775,625 → 782,584 | 1.009× [1.006, 1.035] | 334,209 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | µs | 1,792 → 1,750 | 1.023× [0.851, 1.024] | 1,666 → 1,792 | 1.074× [1.050, 1.131] | 318,916 |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,542 → 1,583 | 1.055× [0.872, 1.081] | 1,458 → 1,500 | 1.029× [0.948, 1.088] | 316,083 |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7 → 7,292 | 1.042× [0.959, 1.135] | 7,459 → 6,916 | 0.927× [0.778, 0.982] | 322,500 |
| GROUP BY COUNT · prima chiamata | ms | 1,743 → 1,769 | 1.022× [1.000, 1.054] | 1,752 → 1,771 | 1.009× [0.990, 1.020] | 1,342 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,004 | 1.105× [0.715, 1.419] | 0,004 → 0,003 | 0.897× [0.573, 0.912] | 1,339 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.945× [0.889, 1.094] | 0,003 → 0,003 | 0.941× [0.931, 0.956] | 1,303 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 → 0,008 | 1.036× [0.890, 1.826] | 0,010 → 0,009 | 0.872× [0.783, 0.955] | 1,348 |
| Ricerca puntuale · prima chiamata | µs | 47,333 → 49,250 | 1.041× [0.992, 1.251] | 108,083 → 104,708 | 1.028× [0.969, 1.047] | 30,041 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,334 → 2,375 | 1.000× [0.928, 1.076] | 2,583 → 2,791 | 1.063× [0.869, 1.097] | 20,875 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,166 → 2,042 | 0.960× [0.943, 1.000] | 2,250 → 2,167 | 0.963× [0.889, 1.020] | 18,500 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,250 → 6,250 | 1.056× [0.987, 1.373] | 6,125 → 6,084 | 0.986× [0.930, 1.020] | 23,792 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 108,167 → 118,459 | 1.030× [1.005, 1.210] | 190,125 → 200,458 | 1.032× [1.013, 1.054] | 160,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,750 → 32,083 | 0.969× [0.959, 1.008] | 33,458 → 31,833 | 0.951× [0.951, 0.992] | 133,292 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,833 → 31,833 | 0.990× [0.987, 1.024] | 31,625 → 31,500 | 0.992× [0.988, 0.996] | 131,125 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 40,375 → 44,958 | 1.149× [1.114, 1.241] | 41,125 → 41,459 | 1.004× [0.989, 1.063] | 141,959 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| Picco RSS, commit | MiB | 11,625 → 11,594 | 0.997× [0.996, 1.005] | 11,531 → 11,641 | 1.007× [1.000, 1.009] | 8 |
| Picco RSS, consolidamento | MiB | — | — | 13,016 → 13,172 | 1.008× [1.005, 1.014] | — |
| Picco RSS, caricamento sql | MiB | 8,219 → 8,203 | 0.998× [0.998, 1.002] | 8,172 → 8,234 | 1.008× [1.000, 1.008] | 8 |
| File principale | MiB | 1,453 → 1,453 | 1.000× [1.000, 1.000] | 2,672 → 2,672 | 1.000× [1.000, 1.000] | 0,895 |
| File principale per riga | B/riga | 152,37 → 152,37 | 1.000× [1.000, 1.000] | 280,17 → 280,17 | 1.000× [1.000, 1.000] | 93,80 |
| Picco RSS, apertura e ddl | MiB | 6,562 → 6,531 | 0.995× [0.993, 0.998] | 6,578 → 6,531 | 0.993× [0.991, 0.998] | 6,531 |
| Picco RSS | MiB | 12,562 → 12,547 | 0.999× [0.996, 1.011] | 14,094 → 14,219 | 1.008× [1.003, 1.011] | 8,688 |
| Picco RSS, riapertura | MiB | 12,531 → 12,547 | 1.001× [0.999, 1.011] | 14,094 → 14,219 | 1.008× [1.003, 1.011] | 8,594 |
| Picco RSS, transazione con rollback | MiB | 12,500 → 12,531 | 1.002× [1.000, 1.011] | 14,062 → 14,188 | 1.009× [1.006, 1.010] | 8,578 |
| RSS corrente | MiB | 12,562 → 12,547 | 0.999× [0.996, 1.011] | 14,094 → 14,219 | 1.008× [1.003, 1.011] | 8,688 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,925 → 3,925 | 1.000× [1.000, 1.000] | 4,114 → 4,114 | 1.000× [1.000, 1.000] | 2,118 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,492 → 2,492 | 1.000× [1.000, 1.000] | 4,803 → 4,803 | 1.000× [1.000, 1.000] | 0,828 |
| Potenza media attribuita | W | 0,7929 → 0,7673 | 0.968× [0.961, 1.064] | 0,7162 → 0,7179 | 0.991× [0.978, 1.037] | 1,0399 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 41 → 45 | 1.098× [1.098, 1.098] | 63 → 63 | 0.984× [0.889, 1.016] | 23 |
| CPU totale per riga logica del carico | ns/riga | 4.092,90 → 4.216,90 | 1.022× [0.961, 1.030] | 5.384,70 → 5.306,50 | 0.985× [0.926, 1.046] | 4.813,10 |
| CPU di sistema | ms | 7,434 → 8,228 | 1.068× [0.981, 1.155] | 13,409 → 12,579 | 0.952× [0.835, 1.026] | 6,571 |
| CPU totale | ms | 40,929 → 42,169 | 1.022× [0.961, 1.030] | 53,847 → 53,065 | 0.985× [0.926, 1.046] | 48,131 |
| CPU utente | ms | 33,808 → 33,941 | 1.004× [0.957, 1.012] | 40,403 → 40,267 | 0.997× [0.955, 1.053] | 41,546 |
| Occupazione CPU del processo | % | 56,63 → 56,15 | 0.991× [0.979, 1.024] | 55,42 → 54,18 | 0.972× [0.968, 1.031] | 74,03 |
| RSS corrente a fine telemetria | MiB | 12,562 → 12,547 | 0.999× [0.996, 1.011] | 14,094 → 14,219 | 1.008× [1.003, 1.011] | 8,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 5,703 → 5,703 | 1.000× [1.000, 1.000] | 10,992 → 10,992 | 1.000× [1.000, 1.000] | 1,895 |
| Velocità di scrittura attribuita | MiB/s | 78,913 → 76,308 | 0.962× [0.958, 1.066] | 110,256 → 111,159 | 0.985× [0.983, 1.050] | 28,684 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 57,415 → 57,362 | 0.999× [0.999, 1.010] | 71,359 → 70,991 | 0.995× [0.987, 1.006] | 67,966 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.741,52 → 5.736,22 | 0.999× [0.999, 1.010] | 7.135,93 → 7.099,06 | 0.995× [0.987, 1.006] | 6.796,64 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 460 → 459 | 0.998× [0.996, 1.020] | 558 → 566 | 1.013× [1.004, 1.018] | 217 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 12,562 → 12,547 | 0.999× [0.996, 1.011] | 14,094 → 14,219 | 1.008× [1.003, 1.011] | 8,688 |
| Intervallo wall della telemetria | ms | 72,271 → 74,739 | 1.039× [0.938, 1.044] | 99,697 → 98,887 | 1.015× [0.952, 1.018] | 66,048 |

### Scala e persistenza — 100.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 72,406 → 81,553 | 1.110× [0.995, 1.166] | 65,118 → 82,338 | 1.257× [1.213, 1.278] | 31,190 |
| Commit | ms | 72,406 → 81,553 | 1.110× [0.995, 1.166] | 65,118 → 82,338 | 1.257× [1.213, 1.278] | 9,220 |
| Caricamento con tutte le fasi previste | ms | 356,233 → 363,160 | 1.019× [0.927, 1.054] | 475,323 → 499,245 | 1.042× [1.026, 1.069] | 350,309 |
| Righe, tutte le fasi previste | righe/s | 280.715,3 → 275.360,3 | 0.981× [0.949, 1.079] | 210.383,1 → 200.302,4 | 0.960× [0.936, 0.975] | 285.462,4 |
| Consolidamento | ms | — | — | 119,396 → 129,972 | 1.083× [1.019, 1.132] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 528.652,99 → 543.124,05 | 0.967× [0.963, 1.027] | 558.222,62 → 472.545,13 | 0.901× [0.847, 0.933] | 520,74 |
| Caricamento durevole | ms | 356,233 → 363,160 | 1.019× [0.927, 1.054] | 358,095 → 368,126 | 1.028× [1.028, 1.047] | 350,309 |
| Righe durevoli | righe/s | 280.715,3 → 275.360,3 | 0.981× [0.949, 1.079] | 279.255,3 → 271.646,2 | 0.973× [0.955, 0.973] | 285.462,4 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 49.874,81 → 63.291,14 | 1.189× [1.094, 1.285] | 52.151,78 → 63.968,07 | 1.227× [1.184, 1.283] | 56.286,02 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 215.433,67 → 256.976,92 | 1.295× [0.985, 1.313] | 192.611,43 → 193.236,71 | 0.907× [0.746, 1.003] | 188,04 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 180.727,25 → 193.550,88 | 1.071× [0.768, 1.176] | 192.931,01 → 215.053,76 | 0.991× [0.966, 1.115] | 51,50 |
| Caricamento SQL | ms | 284,114 → 287,858 | 0.996× [0.912, 1.026] | 289,352 → 284,764 | 0.984× [0.974, 0.999] | 319,656 |
| Righe caricate | righe/s | 351.971,1 → 347.393,7 | 1.004× [0.975, 1.097] | 345.599,3 → 351.168,4 | 1.016× [1.001, 1.027] | 312.836,6 |
| Apertura e DDL | ms | 20,813 → 14,122 | 0.685× [0.557, 0.686] | 21,420 → 13,337 | 0.635× [0.594, 0.769] | 10,308 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 329.663,08 → 274.604,57 | 0.929× [0.831, 0.983] | 280.379,07 → 264.312,52 | 0.943× [0.795, 1.202] | 46.802,02 |
| Riapertura | µs | 253,291 → 270,291 | 0.974× [0.930, 1.084] | 257,666 → 289,625 | 1.046× [0.987, 1.144] | 777 |
| Transazione con rollback | µs | 56,583 → 59,708 | 0.950× [0.841, 1.183] | 52,625 → 61,041 | 1.201× [1.054, 1.205] | 19,500 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.629,81 → 27.254,05 | 0.918× [0.781, 0.970] | 28.544,19 → 29.090,91 | 0.991× [0.987, 1.047] | 7.465,03 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,127 → 0,113 | 1.009× [0.639, 1.379] | 0,083 → 0,116 | 1.379× [1.122, 1.385] | 2,450 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 0.923× [0.822, 1.039] | 0,001 → 0,001 | 1.077× [0.960, 1.159] | 1,912 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000875 → 0,000875 | 0.952× [0.921, 1.050] | 0,000958 → 0,001 | 1.087× [0.955, 1.174] | 1,895 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.094× [1.008, 1.113] | 0,005 → 0,006 | 1.165× [1.091, 1.261] | 1,983 |
| Equi-JOIN · prima chiamata | µs | 64,125 → 79,375 | 1.119× [1.043, 1.323] | 65,250 → 80,166 | 1.214× [1.213, 1.229] | 37,708 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 18,458 → 13,417 | 0.722× [0.706, 1.025] | 16,333 → 13,541 | 0.816× [0.647, 0.908] | 16,083 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,292 → 12,667 | 0.997× [0.781, 1.013] | 13,833 → 12,792 | 0.934× [0.911, 0.984] | 14,833 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,958 → 25,750 | 0.887× [0.753, 0.889] | 32,917 → 24,833 | 0.754× [0.721, 0.845] | 25,042 |
| SUM filtrata · prima chiamata | ms | 8,514 → 8,398 | 0.985× [0.899, 1.100] | 7,687 → 7,950 | 1.034× [0.993, 1.062] | 5,259 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 1.023× [0.855, 1.025] | 0,002 → 0,002 | 1.098× [1.043, 1.163] | 5,321 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,002 → 0,002 | 1.000× [0.948, 1.086] | 0,002 → 0,002 | 0.975× [0.973, 1.111] | 5,230 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,015 → 0,013 | 0.881× [0.663, 1.045] | 0,018 → 0,017 | 1.133× [0.947, 1.484] | 5,406 |
| GROUP BY COUNT · prima chiamata | ms | 8,474 → 8,551 | 0.976× [0.932, 1.119] | 8,051 → 8,008 | 1.003× [0.995, 1.037] | 19,845 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 → 0,003 | 1.000× [0.900, 1.050] | 0,003 → 0,003 | 1.000× [0.711, 1.103] | 19,411 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 1.032× [0.880, 1.060] | 0,003 → 0,003 | 1.046× [0.886, 1.109] | 19,263 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,013 → 0,012 | 0.963× [0.702, 1.442] | 0,010 → 0,011 | 1.009× [0.973, 1.220] | 19,504 |
| Ricerca puntuale · prima chiamata | µs | 48,041 → 54 | 1.034× [0.888, 1.211] | 111,750 → 122,459 | 1.096× [1.041, 1.128] | 45,875 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,333 → 2,375 | 1.000× [0.971, 1.018] | 2,667 → 3 | 1.125× [0.875, 1.685] | 21,500 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,042 → 2,083 | 0.982× [0.959, 1.020] | 2,125 → 2,125 | 0.961× [0.944, 1.040] | 18,417 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6 → 7 | 1.175× [1.040, 1.493] | 6,208 → 6,583 | 1.081× [1.006, 1.090] | 24,166 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 106,750 → 118,417 | 1.113× [0.968, 1.137] | 196,083 → 205 | 1.046× [1.014, 1.180] | 157,541 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,458 → 32,084 | 0.988× [0.981, 1.001] | 33 → 31,875 | 0.972× [0.948, 0.993] | 134,125 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,750 → 31,458 | 0.992× [0.991, 0.994] | 31,750 → 31,209 | 0.991× [0.976, 0.997] | 131,125 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 38,833 → 47,250 | 1.200× [1.178, 2.033] | 42,333 → 45,750 | 1.081× [0.997, 1.234] | 138,500 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| Picco RSS, commit | MiB | 14 → 14,016 | 1.001× [0.994, 1.002] | 13,953 → 14,016 | 1.004× [0.992, 1.008] | 9,359 |
| Picco RSS, consolidamento | MiB | — | — | 14,703 → 14,781 | 1.005× [0.994, 1.010] | — |
| Picco RSS, caricamento sql | MiB | 8,219 → 8,188 | 1.000× [0.991, 1.004] | 8,203 → 8,219 | 1.002× [0.983, 1.010] | 9,359 |
| File principale | MiB | 12,938 → 12,938 | 1.000× [1.000, 1.000] | 24,094 → 24,094 | 1.000× [1.000, 1.000] | 8,969 |
| File principale per riga | B/riga | 135,66 → 135,66 | 1.000× [1.000, 1.000] | 252,64 → 252,64 | 1.000× [1.000, 1.000] | 94,04 |
| Picco RSS, apertura e ddl | MiB | 6,594 → 6,531 | 0.991× [0.991, 0.995] | 6,609 → 6,531 | 0.988× [0.988, 0.991] | 6,547 |
| Picco RSS | MiB | 14,938 → 14,938 | 1.000× [0.996, 1.010] | 15,797 → 15,875 | 1.004× [1.003, 1.005] | 11,641 |
| Picco RSS, riapertura | MiB | 14,922 → 14,938 | 1.001× [0.996, 1.010] | 15,797 → 15,875 | 1.004× [1.004, 1.005] | 11,641 |
| Picco RSS, transazione con rollback | MiB | 14,906 → 14,922 | 1.001× [0.996, 1.013] | 15,766 → 15,875 | 1.005× [1.003, 1.007] | 11,609 |
| RSS corrente | MiB | 14,938 → 14,938 | 1.000× [0.996, 1.010] | 15,797 → 15,875 | 1.004× [1.003, 1.005] | 11,641 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 5,123 → 5,123 | 1.000× [1.000, 1.000] | 5,315 → 5,315 | 1.000× [1.000, 1.000] | 2,257 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,896 → 2,896 | 1.000× [1.000, 1.000] | 5,594 → 5,594 | 1.000× [1.000, 1.000] | 0,885 |
| Potenza media attribuita | W | 1,2874 → 1,2743 | 0.983× [0.973, 1.092] | 1,2294 → 1,2070 | 0.982× [0.959, 0.991] | 1,2896 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 54 → 57 | 0.963× [0.891, 1.056] | 130 → 122 | 0.938× [0.815, 0.945] | 40 |
| CPU totale per riga logica del carico | ns/riga | 3.634,15 → 3.607,81 | 0.998× [0.900, 1.023] | 4.619,07 → 4.751,62 | 1.034× [1.029, 1.042] | 5.081,01 |
| CPU di sistema | ms | 55,426 → 54,366 | 0.994× [0.783, 1.079] | 82,397 → 102,055 | 1.239× [1.146, 1.299] | 78,542 |
| CPU totale | ms | 363,415 → 360,781 | 0.998× [0.900, 1.023] | 461,907 → 475,162 | 1.034× [1.029, 1.042] | 508,101 |
| CPU utente | ms | 307,989 → 311,838 | 0.998× [0.919, 1.013] | 374,660 → 375,185 | 0.998× [0.979, 1.001] | 429,559 |
| Occupazione CPU del processo | % | 91,65 → 90,78 | 0.993× [0.990, 0.994] | 89,37 → 89,83 | 1.005× [0.996, 1.015] | 96,24 |
| RSS corrente a fine telemetria | MiB | 14,938 → 14,938 | 1.000× [0.996, 1.010] | 15,797 → 15,875 | 1.004× [1.003, 1.005] | 11,625 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 66,285 → 66,285 | 1.000× [1.000, 1.000] | 128,047 → 128,047 | 1.000× [1.000, 1.000] | 20,246 |
| Velocità di scrittura attribuita | MiB/s | 167,279 → 166,781 | 0.993× [0.970, 1.105] | 247,743 → 240,660 | 0.977× [0.956, 0.982] | 38,432 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 511,691 → 511,796 | 0.990× [0.988, 1.003] | 635,845 → 638,756 | 1.005× [1.003, 1.009] | 680,191 |
| Energia attribuita per riga logica del carico | nJ/riga | 5.116,91 → 5.117,96 | 0.990× [0.988, 1.003] | 6.358,45 → 6.387,56 | 1.005× [1.003, 1.009] | 6.801,91 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 612 → 612 | 1.000× [0.993, 1.016] | 667 → 672 | 1.006× [1.004, 1.007] | 406 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 14,938 → 14,938 | 1.000× [0.996, 1.010] | 15,797 → 15,875 | 1.004× [1.003, 1.005] | 11,641 |
| Intervallo wall della telemetria | ms | 396,254 → 397,438 | 1.007× [0.905, 1.031] | 516,855 → 532,066 | 1.023× [1.018, 1.046] | 526,806 |

### Scala e persistenza — 1.000.000 righe × 30 colonne (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 518,692 → 532,926 | 1.039× [0.983, 1.067] | 527,910 → 514,523 | 0.971× [0.957, 1.016] | 113,309 |
| Commit | ms | 518,692 → 532,926 | 1.039× [0.983, 1.067] | 527,910 → 514,523 | 0.971× [0.957, 1.016] | 9,046 |
| Caricamento con tutte le fasi previste | s | 3,337 → 3,347 | 1.004× [1.003, 1.011] | 4,453 → 4,464 | 0.998× [0.991, 1.004] | 3,340 |
| Righe, tutte le fasi previste | righe/s | 299.633,5 → 298.812,7 | 0.996× [0.989, 0.997] | 224.559,0 → 224.021,6 | 1.002× [0.996, 1.009] | 299.378,0 |
| Consolidamento | s | — | — | 1,105 → 1,121 | 1.015× [1.007, 1.028] | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 517.116,56 → 510.568,77 | 1.009× [0.900, 1.034] | 491.883,92 → 491.787,15 | 1.004× [0.984, 1.066] | 41,75 |
| Caricamento durevole | s | 3,337 → 3,347 | 1.004× [1.003, 1.011] | 3,349 → 3,344 | 0.995× [0.980, 1.000] | 3,340 |
| Righe durevoli | righe/s | 299.633,5 → 298.812,7 | 0.996× [0.989, 0.997] | 298.630,2 → 299.009,3 | 1.005× [1.000, 1.021] | 299.378,0 |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 51.436,10 → 58.027,53 | 1.058× [1.035, 1.205] | 51.634,22 → 58.279,81 | 1.084× [1.062, 1.130] | 54.769,91 |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 158.942,08 → 178.037,32 | 1.058× [0.847, 1.633] | 141.011,90 → 142.013,18 | 1.007× [0.983, 1.513] | 16,91 |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 99.011,86 → 141.338,76 | 1.658× [0.765, 1.674] | 100.333,11 → 128.070,49 | 1.284× [1.026, 1.438] | 4,76 |
| Caricamento SQL | s | 2,819 → 2,815 | 1.006× [0.991, 1.008] | 2,825 → 2,830 | 0.992× [0.984, 1.005] | 3,227 |
| Righe caricate | righe/s | 354.771,2 → 355.265,3 | 0.994× [0.992, 1.009] | 353.964,1 → 353.375,0 | 1.009× [0.995, 1.016] | 309.890,1 |
| Apertura e DDL | ms | 23,306 → 13,423 | 0.628× [0.540, 0.660] | 26,422 → 14,882 | 0.620× [0.490, 0.626] | 12,947 |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 224.315,84 → 322.580,65 | 1.434× [1.008, 1.651] | 252.640,09 → 259.740,26 | 0.967× [0.946, 1.104] | 46.421,81 |
| Riapertura | ms | 0,335 → 0,297 | 0.889× [0.757, 1.258] | 0,373 → 0,372 | 0.992× [0.832, 1.049] | 1,006 |
| Transazione con rollback | µs | 69,875 → 57,292 | 0.775× [0.739, 1.265] | 71,375 → 73,125 | 1.025× [0.752, 1.058] | 23 |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 29.090,91 → 28.832,24 | 0.991× [0.941, 1.015] | 28.551,03 → 29.175,78 | 1.031× [1.001, 1.115] | 7.339,44 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| COUNT(*) · prima chiamata | ms | 0,109 → 0,122 | 1.073× [1.007, 1.392] | 0,121 → 0,132 | 1.002× [0.946, 1.449] | 24,754 |
| COUNT(*), ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| COUNT(*), ripetuta · P50 | ms | 0,001 → 0,001 | 1.000× [0.893, 1.001] | 0,001 → 0,001 | 0.889× [0.863, 0.893] | 23,823 |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000958 → 0,000875 | 0.913× [0.912, 1.048] | 0,000958 → 0,000875 | 0.913× [0.913, 0.920] | 23,708 |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 → 0,005 | 1.075× [0.929, 1.241] | 0,006 → 0,006 | 1.069× [0.925, 1.105] | 24,127 |
| Equi-JOIN · prima chiamata | µs | 69,625 → 76,250 | 1.019× [0.902, 1.227] | 78,166 → 86,875 | 1.048× [0.863, 1.171] | 37,333 |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Equi-JOIN, ripetuta · P50 | µs | 16,250 → 14,375 | 0.885× [0.761, 0.988] | 18,166 → 14,667 | 0.818× [0.807, 0.846] | 16,250 |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,416 → 12,958 | 0.972× [0.966, 1.027] | 13,334 → 12,667 | 0.961× [0.927, 0.962] | 15,042 |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 30,583 → 28,458 | 0.898× [0.856, 1.086] | 29,375 → 28,750 | 0.987× [0.958, 1.027] | 25,375 |
| SUM filtrata · prima chiamata | ms | 80,277 → 80,839 | 0.987× [0.965, 1.132] | 80,589 → 80,452 | 0.985× [0.954, 1.006] | 58,457 |
| SUM filtrata, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| SUM filtrata, ripetuta · P50 | ms | 0,002 → 0,002 | 0.911× [0.894, 0.999] | 0,002 → 0,002 | 0.978× [0.931, 1.103] | 60,182 |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 → 0,002 | 1.028× [0.923, 1.057] | 0,002 → 0,002 | 1.000× [1.000, 1.000] | 56,320 |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,022 → 0,021 | 0.955× [0.523, 1.532] | 0,028 → 0,028 | 0.984× [0.601, 1.021] | 60,755 |
| GROUP BY COUNT · prima chiamata | ms | 86,737 → 89,937 | 0.975× [0.923, 1.139] | 85,782 → 86,159 | 1.001× [0.969, 1.011] | 212,329 |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 → 0,003 | 0.788× [0.774, 0.843] | 0,003 → 0,003 | 0.934× [0.459, 1.041] | 211,292 |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 → 0,003 | 0.958× [0.931, 0.970] | 0,003 → 0,003 | 0.955× [0.875, 0.984] | 208,509 |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,025 → 0,022 | 0.736× [0.620, 1.618] | 0,034 → 0,026 | 0.725× [0.710, 1.311] | 213,164 |
| Ricerca puntuale · prima chiamata | µs | 84,458 → 63,708 | 0.754× [0.692, 1.430] | 156,917 → 156,708 | 1.028× [0.797, 1.034] | 85,417 |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Ricerca puntuale, ripetuta · P50 | µs | 2,625 → 2,292 | 0.841× [0.833, 1.057] | 2,667 → 2,750 | 1.000× [0.896, 1.031] | 22 |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,208 → 2,083 | 0.944× [0.877, 1.000] | 2,041 → 2,041 | 0.980× [0.979, 1.000] | 18,709 |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 8,333 → 6,209 | 0.755× [0.573, 0.961] | 7,416 → 6,709 | 0.982× [0.866, 1.202] | 23,416 |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 119,750 → 129,458 | 1.080× [0.946, 1.228] | 290,917 → 319,167 | 1.024× [0.979, 1.132] | 168,250 |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 → 5 | 1.000× [1.000, 1.000] | 5 → 5 | 1.000× [1.000, 1.000] | 5 |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 32,584 → 32,042 | 0.992× [0.967, 1.005] | 33 → 31,958 | 0.958× [0.952, 1.006] | 137,750 |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,292 → 31,625 | 1.008× [0.992, 1.021] | 32,041 → 31,542 | 0.991× [0.982, 0.996] | 131,792 |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 41,583 → 42,375 | 1.041× [0.992, 1.195] | 42,750 → 43,917 | 0.972× [0.737, 1.111] | 138,917 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 144,109 → 144,109 | 1.000× [1.000, 1.000] | 256,109 → 256,109 | 1.000× [1.000, 1.000] | 96,062 |
| Picco RSS, commit | MiB | 14,062 → 14,094 | 1.009× [1.002, 1.011] | 14,047 → 14,047 | 1.004× [0.996, 1.006] | 9,656 |
| Picco RSS, consolidamento | MiB | — | — | 14,344 → 14,469 | 1.008× [1.001, 1.009] | — |
| Picco RSS, caricamento sql | MiB | 8,203 → 8,234 | 1.004× [1.002, 1.017] | 8,219 → 8,188 | 1.000× [0.985, 1.002] | 9,656 |
| File principale | MiB | 129,812 → 129,812 | 1.000× [1.000, 1.000] | 240,516 → 240,516 | 1.000× [1.000, 1.000] | 89,723 |
| File principale per riga | B/riga | 136,12 → 136,12 | 1.000× [1.000, 1.000] | 252,20 → 252,20 | 1.000× [1.000, 1.000] | 94,08 |
| Picco RSS, apertura e ddl | MiB | 6,594 → 6,547 | 0.993× [0.993, 0.995] | 6,594 → 6,531 | 0.993× [0.988, 0.993] | 6,547 |
| Picco RSS | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,469 → 15,656 | 1.012× [1.006, 1.015] | 11,969 |
| Picco RSS, riapertura | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,453 → 15,656 | 1.012× [1.006, 1.015] | 11,969 |
| Picco RSS, transazione con rollback | MiB | 14,938 → 15,078 | 1.016× [1.005, 1.018] | 15,438 → 15,641 | 1.012× [1.006, 1.015] | 11,969 |
| RSS corrente | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,469 → 15,656 | 1.012× [1.006, 1.015] | 11,828 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 4,181 → 4,185 | 1.001× [1.000, 1.012] | 4,358 → 4,358 | 1.000× [0.993, 1.000] | 2,248 |
| Scrittura attribuita per byte di payload logico SQL | × | 2,371 → 2,374 | 1.001× [1.000, 1.012] | 4,580 → 4,580 | 1.000× [0.993, 1.000] | 0,881 |
| Potenza media attribuita | W | 1,3926 → 1,3882 | 0.994× [0.994, 0.997] | 1,3221 → 1,3171 | 1.003× [0.995, 1.011] | 1,3005 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 122 → 117 | 0.959× [0.713, 2.686] | 213 → 199 | 0.943× [0.934, 1.126] | 227 |
| CPU totale per riga logica del carico | ns/riga | 3.481,49 → 3.492,17 | 1.006× [1.003, 1.010] | 4.591,36 → 4.582,99 | 0.997× [0.988, 0.999] | 5.100,25 |
| CPU di sistema | ms | 438,170 → 444,659 | 1.003× [0.996, 1.037] | 883,984 → 892,037 | 1.009× [0.986, 1.012] | 737,016 |
| CPU totale | s | 3,481 → 3,492 | 1.006× [1.003, 1.010] | 4,591 → 4,583 | 0.997× [0.988, 0.999] | 5,100 |
| CPU utente | s | 3,043 → 3,055 | 1.007× [0.998, 1.011] | 3,705 → 3,689 | 0.993× [0.983, 1.002] | 4,364 |
| Occupazione CPU del processo | % | 98,30 → 98,46 | 1.002× [1.000, 1.005] | 98,24 → 98,09 | 0.999× [0.997, 1.003] | 99,36 |
| RSS corrente a fine telemetria | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,469 → 15,656 | 1.012× [1.006, 1.015] | 11,812 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 52 → 0 | — | 0 |
| Velocità di lettura attribuita | KiB/s | 0 → 0 | — | 11,008 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | GiB | 0,530 → 0,531 | 1.001× [1.000, 1.012] | 1,024 → 1,024 | 1.000× [0.993, 1.000] | 0,197 |
| Velocità di scrittura attribuita | MiB/s | 152,821 → 152,968 | 1.003× [0.994, 1.004] | 224,446 → 224,041 | 1.004× [0.998, 1.007] | 39,190 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | J | 4,936 → 4,931 | 1.000× [0.995, 1.002] | 6,174 → 6,154 | 0.997× [0.996, 1.000] | 6,688 |
| Energia attribuita per riga logica del carico | nJ/riga | 4.936,09 → 4.930,78 | 1.000× [0.995, 1.002] | 6.173,89 → 6.153,63 | 0.997× [0.996, 1.000] | 6.688,25 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 613 → 621 | 1.023× [1.010, 1.025] | 646 → 658 | 1.019× [1.009, 1.023] | 428 |
| Page-in | unità | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 5 |
| Picco RSS del processo a fine telemetria | MiB | 14,953 → 15,078 | 1.015× [1.006, 1.016] | 15,469 → 15,656 | 1.012× [1.006, 1.015] | 11,969 |
| Intervallo wall della telemetria | s | 3,551 → 3,552 | 1.006× [0.998, 1.008] | 4,670 → 4,672 | 0.993× [0.989, 1.002] | 5,147 |

### Operazioni CRUD durevoli — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 75,79 → 82,01 | 1.070× [1.065, 1.116] | 81,47 → 81,62 | 1.007× [0.978, 1.008] | 88,62 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.148,43 → 1.234,59 | 1.075× [1.044, 1.144] | 1.164,27 → 1.109,49 | 0.957× [0.853, 0.976] | 52.270,53 |
| DELETE batch · frequenza di servizio | op/s | 70,84 → 76,78 | 1.075× [1.066, 1.111] | 76,14 → 75,49 | 0.996× [0.978, 1.004] | 88,46 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 87,73 → 91,67 | 1.045× [1.044, 1.050] | 94,05 → 92,26 | 1.013× [0.965, 1.023] | 88,97 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.422,43 → 3.616,93 | 1.041× [1.040, 1.089] | 3.502,84 → 3.434,37 | 0.983× [0.892, 1.008] | 17.894,16 |
| INSERT batch · frequenza di servizio | op/s | 85,52 → 89,37 | 1.045× [1.045, 1.050] | 91,59 → 89,84 | 1.010× [0.966, 1.022] | 88,51 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 75,33 → 79,45 | 1.055× [1.020, 1.083] | 82,66 → 78,94 | 0.955× [0.941, 1.035] | 83,72 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 647,65 → 675,36 | 1.047× [0.987, 1.065] | 675,65 → 618,00 | 0.934× [0.909, 1.056] | 30.173,48 |
| UPDATE batch · frequenza di servizio | op/s | 67,48 → 71,11 | 1.054× [1.025, 1.073] | 73,70 → 70,94 | 0.952× [0.950, 1.023] | 83,47 |
| Consolidamento | ms | 0 → 0 | — | 13,048 → 11,081 | 0.849× [0.840, 1.009] | 0 |
| Commit in preparazione | ms | 13,610 → 16,448 | 1.234× [1.209, 1.238] | 12,597 → 17,324 | 1.418× [1.375, 1.483] | 9,479 |
| Caricamento in preparazione | ms | 1,746 → 1,488 | 0.841× [0.725, 1.051] | 1,561 → 1,651 | 1.066× [0.873, 1.082] | 0,528 |
| Preparazione | ms | 40,503 → 31,257 | 0.772× [0.769, 0.836] | 48,984 → 43,877 | 0.890× [0.871, 0.896] | 20,280 |
| Apertura e schema in preparazione | ms | 25,393 → 13,381 | 0.524× [0.521, 0.608] | 21,810 → 12,029 | 0.566× [0.510, 0.633] | 10,441 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 88,26 → 95,40 | 1.050× [1.040, 1.090] | 94,55 → 97,33 | 1.029× [1.009, 1.060] | 88,67 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 24.168,93 → 25.273,27 | 1.056× [0.930, 1.071] | 18.775,82 → 17.887,78 | 0.995× [0.840, 1.047] | 89.512,05 |
| DELETE singolo · frequenza di servizio | op/s | 87,96 → 95,04 | 1.050× [1.039, 1.090] | 94,08 → 96,85 | 1.029× [1.008, 1.060] | 88,57 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 87,84 → 90,32 | 1.046× [1.020, 1.085] | 91,89 → 91,64 | 0.997× [0.997, 1.030] | 89,43 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 17.455,44 → 17.869,90 | 1.051× [0.991, 1.073] | 17.629,94 → 16.642,62 | 0.893× [0.790, 1.047] | 74.051,09 |
| INSERT singolo · frequenza di servizio | op/s | 87,41 → 89,85 | 1.046× [1.020, 1.085] | 91,38 → 91,15 | 0.998× [0.996, 1.028] | 89,30 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 89,00 → 94,00 | 1.056× [1.019, 1.063] | 94,09 → 91,49 | 0.963× [0.962, 1.062] | 85,30 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 11.563,43 → 12.340,48 | 1.083× [1.048, 1.088] | 11.853,60 → 11.396,29 | 0.961× [0.840, 1.072] | 58.773,02 |
| UPDATE singolo · frequenza di servizio | op/s | 88,31 → 93,28 | 1.056× [1.020, 1.063] | 93,35 → 90,79 | 0.964× [0.962, 1.060] | 85,16 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch · P50 | ms | 14,157 → 12,818 | 0.932× [0.901, 0.936] | 12,903 → 12,863 | 1.006× [0.986, 1.026] | 10,997 |
| DELETE batch · P95 | ms | 16,420 → 14,935 | 0.903× [0.871, 0.946] | 15,580 → 15,586 | 0.988× [0.978, 1.056] | 11,977 |
| DELETE batch · P99 | ms | 17,474 → 16,020 | 0.917× [0.835, 0.925] | 16,712 → 17,946 | 1.101× [1.073, 1.146] | 15,948 |
| DELETE batch · minimo dei campioni | ms | 11,065 → 10,773 | 0.932× [0.834, 0.981] | 10,854 → 10,682 | 0.985× [0.964, 1.016] | 9,782 |
| DELETE batch · massimo dei campioni | ms | 21,363 → 16,664 | 0.769× [0.765, 1.056] | 17,763 → 21,078 | 1.132× [1.132, 1.197] | 15,970 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, commit e checkpoint · P50 | ms | 13,338 → 12,036 | 0.933× [0.891, 0.935] | 12,037 → 12,007 | 0.998× [0.971, 1.013] | 10,975 |
| DELETE batch, commit e checkpoint · P95 | ms | 14,906 → 13,846 | 0.929× [0.849, 0.951] | 14,081 → 14,075 | 0.984× [0.961, 1.053] | 11,954 |
| DELETE batch, commit e checkpoint · P99 | ms | 15,954 → 14,524 | 0.910× [0.818, 0.918] | 15,195 → 17,354 | 1.142× [1.104, 1.155] | 15,926 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,476 → 10,113 | 0.928× [0.826, 0.981] | 10,101 → 10,025 | 0.999× [0.960, 1.021] | 9,766 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 19,852 → 15,112 | 0.747× [0.719, 1.060] | 16,263 → 19,708 | 1.141× [1.119, 1.212] | 15,947 |
| DELETE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE batch, esecuzione · P50 | µs | 705,896 → 730,916 | 0.978× [0.976, 1.035] | 716,146 → 757,229 | 1.057× [0.982, 1.180] | 21,146 |
| DELETE batch, esecuzione · P95 | ms | 1,518 → 1,504 | 0.989× [0.985, 0.994] | 1,514 → 1,540 | 1.018× [0.988, 1.034] | 0,024 |
| DELETE batch, esecuzione · P99 | ms | 1,533 → 1,532 | 0.999× [0.991, 1.003] | 1,540 → 1,575 | 1.010× [1.009, 1.042] | 0,026 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 575,792 → 573,834 | 0.996× [0.995, 1.001] | 578,791 → 572,750 | 0.991× [0.990, 1.001] | 7,083 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,576 → 1,551 | 0.969× [0.960, 1.007] | 1,561 → 1,589 | 1.018× [1.007, 1.040] | 0,030 |
| INSERT batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch · P50 | ms | 11,717 → 11,260 | 0.961× [0.947, 0.962] | 10,901 → 11,178 | 0.992× [0.977, 1.030] | 11,021 |
| INSERT batch · P95 | ms | 12,861 → 12,554 | 0.931× [0.929, 0.976] | 12,569 → 12,447 | 0.990× [0.964, 1.029] | 12,011 |
| INSERT batch · P99 | ms | 13,590 → 13,311 | 1.012× [0.889, 1.300] | 12,783 → 14,166 | 1.116× [0.961, 1.277] | 12,099 |
| INSERT batch · minimo dei campioni | ms | 9,194 → 9,062 | 0.986× [0.961, 0.988] | 8,915 → 8,935 | 1.018× [0.978, 1.051] | 9,944 |
| INSERT batch · massimo dei campioni | ms | 17,379 → 15,827 | 0.982× [0.911, 1.104] | 13,123 → 17,825 | 1.385× [1.138, 1.416] | 13,661 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, commit e checkpoint · P50 | ms | 11,434 → 10,991 | 0.960× [0.954, 0.962] | 10,565 → 10,880 | 0.975× [0.974, 1.036] | 10,976 |
| INSERT batch, commit e checkpoint · P95 | ms | 12,599 → 12,310 | 0.946× [0.927, 0.977] | 12,286 → 12,147 | 0.989× [0.952, 1.020] | 11,950 |
| INSERT batch, commit e checkpoint · P99 | ms | 13,036 → 12,758 | 0.996× [0.888, 1.332] | 12,511 → 13,877 | 1.116× [0.981, 1.283] | 12,045 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,944 → 8,779 | 0.981× [0.960, 0.993] | 8,656 → 8,668 | 1.020× [0.974, 1.038] | 9,884 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 16,928 → 15,616 | 0.982× [0.922, 1.108] | 12,574 → 17,478 | 1.392× [1.150, 1.454] | 13,591 |
| INSERT batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT batch, esecuzione · P50 | µs | 267,854 → 256,750 | 0.959× [0.925, 1.028] | 260,542 → 278,792 | 1.070× [0.933, 1.147] | 60,167 |
| INSERT batch, esecuzione · P95 | µs | 554,834 → 347,708 | 0.627× [0.618, 0.989] | 543,917 → 517,750 | 1.060× [0.928, 1.065] | 71,291 |
| INSERT batch, esecuzione · P99 | µs | 567,666 → 559,500 | 0.991× [0.973, 0.997] | 571,917 → 568,792 | 0.995× [0.960, 1.062] | 76,916 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 205,583 → 204 | 0.992× [0.981, 0.993] | 205 → 202,917 | 0.990× [0.990, 1.009] | 20,541 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 575,708 → 567,125 | 0.976× [0.968, 0.993] | 590,125 → 579,917 | 0.983× [0.961, 1.069] | 90 |
| UPDATE batch · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch · P50 | ms | 14,601 → 13,610 | 0.949× [0.926, 0.976] | 13,371 → 13,663 | 1.019× [0.977, 1.035] | 11,930 |
| UPDATE batch · P95 | ms | 17,404 → 16,679 | 0.958× [0.887, 1.000] | 16,404 → 17,298 | 1.046× [1.034, 1.065] | 12,119 |
| UPDATE batch · P99 | ms | 17,779 → 17,251 | 0.961× [0.819, 1.010] | 17,230 → 19,193 | 1.119× [1.028, 1.132] | 16,933 |
| UPDATE batch · minimo dei campioni | ms | 10,818 → 11,190 | 1.013× [0.989, 1.046] | 11,153 → 11,618 | 1.055× [0.994, 1.064] | 9,919 |
| UPDATE batch · massimo dei campioni | ms | 21,810 → 18,747 | 0.870× [0.811, 1.037] | 17,281 → 19,710 | 1.125× [1.056, 1.283] | 18,859 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, commit e checkpoint · P50 | ms | 13,186 → 12,393 | 0.952× [0.908, 0.987] | 12,038 → 12,401 | 1.030× [0.962, 1.044] | 11,893 |
| UPDATE batch, commit e checkpoint · P95 | ms | 15,099 → 14,645 | 0.970× [0.870, 0.997] | 14,126 → 14,978 | 1.051× [1.042, 1.075] | 12,084 |
| UPDATE batch, commit e checkpoint · P99 | ms | 15,465 → 14,961 | 0.966× [0.749, 1.015] | 14,880 → 17,211 | 1.135× [1.036, 1.226] | 16,881 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 9,881 → 10,208 | 1.018× [1.003, 1.050] | 10,088 → 10,448 | 1.038× [1.007, 1.082] | 9,880 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 20,550 → 17,549 | 0.810× [0.748, 1.133] | 14,942 → 17,343 | 1.142× [1.064, 1.338] | 18,823 |
| UPDATE batch, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE batch, esecuzione · P50 | ms | 1,246 → 1,207 | 0.968× [0.873, 1.005] | 1,200 → 1,445 | 1.210× [0.998, 1.216] | 0,034 |
| UPDATE batch, esecuzione · P95 | ms | 2,344 → 2,349 | 1.003× [0.996, 1.009] | 2,339 → 2,343 | 1.007× [1.000, 1.015] | 0,043 |
| UPDATE batch, esecuzione · P99 | ms | 2,357 → 2,370 | 1.000× [0.998, 1.009] | 2,350 → 2,376 | 1.014× [1.002, 1.016] | 0,065 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 896,250 → 895,750 | 0.997× [0.994, 1.008] | 895,250 → 896,125 | 1.001× [0.994, 1.005] | 10,542 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,372 → 2,410 | 1.002× [0.998, 1.016] | 2,360 → 2,404 | 1.019× [1.001, 1.031] | 0,097 |
| DELETE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo · P50 | ms | 11,031 → 10,838 | 0.921× [0.917, 0.988] | 10,821 → 10,006 | 0.925× [0.915, 0.955] | 11,054 |
| DELETE singolo · P95 | ms | 12,799 → 12,202 | 0.920× [0.883, 0.997] | 12,826 → 11,912 | 0.998× [0.929, 0.999] | 12,003 |
| DELETE singolo · P99 | ms | 12,874 → 12,918 | 0.924× [0.872, 1.005] | 13,773 → 12,979 | 1.009× [0.813, 1.086] | 12,128 |
| DELETE singolo · minimo dei campioni | ms | 8,782 → 7,850 | 0.885× [0.798, 1.108] | 8,852 → 8,835 | 0.998× [0.994, 0.998] | 9,986 |
| DELETE singolo · massimo dei campioni | ms | 14,844 → 18,796 | 0.999× [0.998, 1.266] | 15,173 → 13,940 | 0.919× [0.760, 1.190] | 12,550 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,998 → 10,782 | 0.923× [0.915, 0.987] | 10,767 → 9,979 | 0.927× [0.914, 0.953] | 11,045 |
| DELETE singolo, commit e checkpoint · P95 | ms | 12,730 → 12,174 | 0.920× [0.883, 0.999] | 12,777 → 11,880 | 0.998× [0.930, 1.000] | 11,997 |
| DELETE singolo, commit e checkpoint · P99 | ms | 12,816 → 12,874 | 0.925× [0.872, 1.007] | 13,362 → 12,853 | 0.985× [0.910, 1.079] | 12,116 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,749 → 7,816 | 0.888× [0.796, 1.108] | 8,822 → 8,800 | 0.997× [0.992, 0.997] | 9,967 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 14,808 → 18,735 | 1.000× [0.997, 1.265] | 13,932 → 13,850 | 0.994× [0.758, 1.301] | 12,517 |
| DELETE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| DELETE singolo, esecuzione · P50 | µs | 32,958 → 33 | 0.963× [0.919, 1.054] | 32,979 → 37,917 | 1.133× [1.044, 1.425] | 11,480 |
| DELETE singolo, esecuzione · P95 | µs | 62,792 → 62,334 | 0.967× [0.906, 1.060] | 62,625 → 65,917 | 1.017× [0.982, 1.206] | 14,291 |
| DELETE singolo, esecuzione · P99 | µs | 70,958 → 68,542 | 0.964× [0.898, 1.053] | 66 → 79,375 | 1.060× [1.030, 1.248] | 19,542 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 21,542 → 21,500 | 1.006× [0.985, 1.035] | 21,459 → 21,750 | 1.014× [0.996, 1.023] | 3,625 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,074 → 0,071 | 1.012× [0.858, 1.034] | 1,243 → 1,261 | 0.847× [0.770, 1.105] | 0,021 |
| INSERT singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo · P50 | ms | 11,473 → 11,079 | 0.946× [0.935, 0.973] | 10,876 → 10,959 | 1.004× [0.965, 1.008] | 11,013 |
| INSERT singolo · P95 | ms | 12,540 → 12,608 | 0.938× [0.920, 1.005] | 12,490 → 12,510 | 1.002× [0.987, 1.012] | 11,967 |
| INSERT singolo · P99 | ms | 13,886 → 12,809 | 0.922× [0.916, 0.945] | 13,180 → 13,069 | 0.991× [0.962, 1.083] | 12,062 |
| INSERT singolo · minimo dei campioni | ms | 8,926 → 8,610 | 0.931× [0.894, 0.993] | 8,844 → 8,818 | 0.997× [0.987, 1.024] | 9,903 |
| INSERT singolo · massimo dei campioni | ms | 14,046 → 18,066 | 0.925× [0.914, 1.373] | 15,975 → 13,418 | 0.975× [0.734, 1.062] | 14,985 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, commit e checkpoint · P50 | ms | 11,409 → 11,026 | 0.946× [0.935, 0.973] | 10,798 → 10,912 | 1.004× [0.965, 1.011] | 10,998 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,496 → 12,544 | 0.939× [0.923, 1.004] | 12,399 → 12,421 | 1.002× [0.985, 1.017] | 11,951 |
| INSERT singolo, commit e checkpoint · P99 | ms | 13,831 → 12,767 | 0.922× [0.920, 0.946] | 13,146 → 13,008 | 0.992× [0.964, 1.083] | 12,049 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 8,896 → 8,561 | 0.935× [0.897, 0.991] | 8,793 → 8,766 | 0.997× [0.986, 1.024] | 9,887 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 14,006 → 17,982 | 0.923× [0.916, 1.375] | 15,923 → 13,321 | 0.975× [0.731, 1.059] | 14,965 |
| INSERT singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| INSERT singolo, esecuzione · P50 | µs | 49,646 → 49,688 | 0.965× [0.933, 1.043] | 49,042 → 54,000 | 1.147× [1.040, 1.319] | 14,062 |
| INSERT singolo, esecuzione · P95 | µs | 96,041 → 92,041 | 0.958× [0.895, 0.984] | 93,959 → 98,583 | 1.008× [0.999, 1.302] | 18,334 |
| INSERT singolo, esecuzione · P99 | µs | 115,167 → 98 | 0.875× [0.827, 0.899] | 106,250 → 104,916 | 0.957× [0.957, 1.345] | 20,500 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 28,916 → 29,667 | 1.026× [0.959, 1.080] | 29,833 → 28,583 | 0.951× [0.943, 0.978] | 4,459 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 135,583 → 109,834 | 0.873× [0.753, 1.572] | 120,167 → 114,375 | 0.952× [0.916, 1.295] | 21,833 |
| UPDATE singolo · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo · P50 | ms | 11,495 → 10,661 | 0.939× [0.927, 0.992] | 10,684 → 10,892 | 1.019× [0.936, 1.063] | 11,892 |
| UPDATE singolo · P95 | ms | 12,736 → 11,979 | 0.978× [0.920, 0.999] | 12,477 → 12,161 | 0.975× [0.962, 1.022] | 12,082 |
| UPDATE singolo · P99 | ms | 12,880 → 12,628 | 0.981× [0.942, 0.985] | 13,345 → 13,526 | 0.958× [0.786, 1.371] | 17,038 |
| UPDATE singolo · minimo dei campioni | ms | 8,749 → 8,931 | 1.018× [0.938, 1.023] | 8,845 → 9,035 | 1.033× [0.963, 1.093] | 9,927 |
| UPDATE singolo · massimo dei campioni | ms | 13,016 → 12,942 | 0.986× [0.915, 1.006] | 17,287 → 13,709 | 0.793× [0.772, 1.360] | 17,112 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,387 → 10,574 | 0.936× [0.929, 0.990] | 10,612 → 10,809 | 1.018× [0.933, 1.061] | 11,880 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 12,627 → 11,859 | 0.980× [0.921, 0.996] | 12,405 → 12,084 | 0.977× [0.956, 1.021] | 12,075 |
| UPDATE singolo, commit e checkpoint · P99 | ms | 12,812 → 12,558 | 0.984× [0.942, 0.985] | 13,173 → 13,452 | 0.960× [0.785, 1.375] | 17,018 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 8,663 → 8,843 | 1.019× [0.938, 1.024] | 8,766 → 8,966 | 1.034× [0.967, 1.095] | 9,908 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,891 → 12,778 | 0.987× [0.908, 1.004] | 17,202 → 13,528 | 0.786× [0.768, 1.371] | 17,092 |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE singolo, esecuzione · P50 | µs | 76,708 → 75,770 | 0.965× [0.955, 0.999] | 77,729 → 79,167 | 1.019× [0.976, 1.164] | 16,688 |
| UPDATE singolo, esecuzione · P95 | µs | 154,250 → 140,417 | 0.910× [0.782, 0.917] | 150,959 → 149,875 | 0.965× [0.952, 1.097] | 25,958 |
| UPDATE singolo, esecuzione · P99 | µs | 158,583 → 152 | 0.952× [0.881, 0.977] | 188,417 → 177,458 | 0.942× [0.810, 1.128] | 31,416 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 51,917 → 52,083 | 1.003× [0.993, 1.013] | 52,291 → 51,834 | 0.991× [0.960, 1.048] | 5,083 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 163,625 → 163 | 0.950× [0.802, 1.068] | 191,667 → 179,042 | 0.934× [0.673, 1.163] | 40,375 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 80,172 → 80,312 | 1.002× [1.001, 1.008] | 80,141 → 80,625 | 1.006× [0.995, 1.007] | 0,020 |
| File principale | MiB | 66,125 → 75,500 | 1.142× [1.142, 1.142] | 66,422 → 75,812 | 1.141× [1.141, 1.141] | 0,020 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,431 → 1,315 | 0.919× [0.919, 0.919] | 1,427 → 1,311 | 0.919× [0.918, 0.919] | 600,800 |
| Potenza media attribuita | W | 0,0642 → 0,0714 | 1.163× [1.078, 1.178] | 0,0663 → 0,0633 | 0.974× [0.875, 1.034] | 0,0071 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 8.223 → 7.900 | 0.961× [0.931, 0.981] | 8.150 → 7.902 | 0.964× [0.962, 0.970] | 8.150 |
| CPU di sistema | ms | 653,415 → 641,559 | 0.982× [0.946, 0.998] | 643,948 → 680,149 | 1.056× [1.003, 1.256] | 321,181 |
| CPU totale | s | 1,504 → 1,456 | 0.968× [0.955, 0.973] | 1,465 → 1,541 | 1.054× [0.996, 1.168] | 0,365 |
| CPU utente | ms | 856,305 → 809,830 | 0.946× [0.935, 0.995] | 829,664 → 860,418 | 1.053× [0.990, 1.100] | 45,039 |
| Occupazione CPU del processo | % | 18,96 → 19,43 | 1.013× [1.004, 1.041] | 19,47 → 20,40 | 1.048× [0.978, 1.180] | 5,10 |
| RSS corrente a fine telemetria | MiB | 10,172 → 10,094 | 0.994× [0.988, 0.997] | 10,422 → 10,516 | 1.009× [1.009, 1.012] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 94,602 → 99,250 | 1.049× [1.049, 1.049] | 94,770 → 99,410 | 1.049× [1.047, 1.049] | 11,734 |
| Velocità di scrittura attribuita | MiB/s | 11,870 → 13,225 | 1.103× [1.098, 1.123] | 12,625 → 13,180 | 1.043× [1.030, 1.059] | 1,710 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 488,297 → 539,683 | 1.106× [1.007, 1.126] | 499,113 → 477,616 | 0.980× [0.866, 1.053] | 48,709 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 133 → 134 | 0.993× [0.977, 1.015] | 138 → 139 | 1.014× [1.000, 1.031] | 34 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,172 → 10,094 | 0.994× [0.988, 0.997] | 10,422 → 10,516 | 1.009× [1.009, 1.012] | 7,172 |
| Intervallo wall della telemetria | s | 7,970 → 7,505 | 0.951× [0.934, 0.956] | 7,506 → 7,542 | 1.006× [0.989, 1.018] | 6,864 |

### Operazioni CRUD durevoli — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 81,74 → 81,80 | 1.001× [0.971, 1.017] | 83,32 → 85,46 | 1.026× [0.990, 1.062] | 89,52 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.234,10 → 1.268,69 | 1.044× [1.013, 1.111] | 1.347,67 → 1.379,59 | 1.010× [0.951, 1.051] | 54.108,75 |
| DELETE batch · frequenza di servizio | op/s | 76,70 → 76,82 | 1.002× [0.979, 1.018] | 78,34 → 80,27 | 1.025× [0.988, 1.062] | 89,36 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 94,03 → 96,05 | 1.006× [0.982, 1.033] | 92,89 → 97,71 | 1.049× [1.038, 1.057] | 89,86 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 3.781,08 → 3.739,54 | 1.039× [0.985, 1.058] | 4.027,59 → 3.889,28 | 0.959× [0.944, 1.027] | 18.474,35 |
| INSERT batch · frequenza di servizio | op/s | 91,75 → 93,64 | 1.005× [0.984, 1.034] | 90,66 → 95,30 | 1.047× [1.038, 1.055] | 89,40 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 86,36 → 82,16 | 0.939× [0.934, 0.978] | 84,92 → 84,26 | 1.001× [0.992, 1.018] | 92,23 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 757,93 → 735,48 | 0.970× [0.954, 0.986] | 819,10 → 782,32 | 0.955× [0.924, 0.979] | 29.708,54 |
| UPDATE batch · frequenza di servizio | op/s | 77,20 → 73,90 | 0.943× [0.936, 0.977] | 76,84 → 76,15 | 0.993× [0.991, 1.012] | 91,93 |
| Consolidamento | ms | 0 → 0 | — | 17,959 → 19,012 | 1.054× [0.946, 1.267] | 0 |
| Commit in preparazione | ms | 16,560 → 19,382 | 1.225× [1.160, 1.314] | 15,665 → 21,276 | 1.361× [1.357, 1.463] | 8,287 |
| Caricamento in preparazione | ms | 3,697 → 3,657 | 0.991× [0.977, 0.994] | 3,669 → 3,668 | 0.999× [0.993, 1.000] | 4,772 |
| Preparazione | ms | 41,420 → 36,728 | 0.878× [0.870, 0.897] | 58,214 → 56,785 | 0.960× [0.958, 1.033] | 22,547 |
| Apertura e schema in preparazione | ms | 21,894 → 13,079 | 0.597× [0.569, 0.666] | 21,775 → 13,318 | 0.600× [0.589, 0.662] | 9,488 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 96,23 → 96,27 | 1.000× [0.948, 1.048] | 94,57 → 97,77 | 1.021× [1.009, 1.040] | 89,88 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 24.626,66 → 26.075,59 | 1.054× [1.038, 1.158] | 3.173,81 → 3.351,16 | 0.960× [0.958, 1.214] | 93.695,69 |
| DELETE singolo · frequenza di servizio | op/s | 95,85 → 95,90 | 1.001× [0.948, 1.049] | 91,83 → 95,00 | 1.026× [1.008, 1.038] | 89,79 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 91,43 → 93,62 | 1.024× [1.024, 1.032] | 95,79 → 96,92 | 1.026× [0.991, 1.028] | 90,12 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 20.346,69 → 21.156,59 | 1.008× [0.936, 1.124] | 22.754,14 → 20.528,59 | 0.902× [0.854, 1.094] | 79.893,90 |
| INSERT singolo · frequenza di servizio | op/s | 91,03 → 93,21 | 1.024× [1.024, 1.033] | 95,40 → 96,49 | 1.026× [0.990, 1.029] | 89,99 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 96,21 → 94,76 | 0.959× [0.939, 0.988] | 99,14 → 98,27 | 0.994× [0.989, 1.024] | 89,02 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 12.152,19 → 13.202,77 | 1.086× [0.940, 1.106] | 13.241,38 → 11.718,45 | 0.954× [0.863, 0.960] | 47.618,82 |
| UPDATE singolo · frequenza di servizio | op/s | 95,46 → 93,96 | 0.960× [0.940, 0.987] | 98,40 → 97,52 | 0.993× [0.989, 1.023] | 88,84 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch · P50 | ms | 12,782 → 13,093 | 1.019× [1.010, 1.036] | 12,576 → 12,348 | 0.971× [0.949, 1.021] | 10,954 |
| DELETE batch · P95 | ms | 14,208 → 14,114 | 0.993× [0.992, 1.014] | 14,064 → 14,046 | 0.986× [0.932, 0.999] | 11,947 |
| DELETE batch · minimo dei campioni | ms | 11,285 → 11,795 | 1.045× [0.959, 1.120] | 10,908 → 10,808 | 0.991× [0.933, 1.033] | 9,916 |
| DELETE batch · massimo dei campioni | ms | 19,522 → 15,431 | 0.790× [0.651, 0.951] | 15,108 → 14,247 | 0.943× [0.688, 1.464] | 12,164 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,989 → 12,292 | 1.025× [1.012, 1.041] | 11,843 → 11,596 | 0.976× [0.945, 1.007] | 10,932 |
| DELETE batch, commit e checkpoint · P95 | ms | 13,519 → 13,358 | 0.988× [0.956, 1.034] | 13,173 → 12,914 | 0.980× [0.942, 0.984] | 11,938 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 10,602 → 11,084 | 1.045× [0.972, 1.146] | 10,242 → 10,095 | 0.986× [0.937, 1.052] | 9,892 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 18,028 → 13,925 | 0.772× [0.629, 0.987] | 14,293 → 13,655 | 0.955× [0.666, 1.473] | 12,137 |
| DELETE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE batch, esecuzione · P50 | µs | 723,312 → 696,417 | 0.982× [0.899, 0.998] | 681,479 → 678,583 | 0.996× [0.900, 1.029] | 20,770 |
| DELETE batch, esecuzione · P95 | ms | 1,502 → 1,479 | 0.981× [0.609, 0.988] | 0,879 → 1,088 | 0.999× [0.730, 1.299] | 0,024 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 588,500 → 580,667 | 0.982× [0.982, 1.005] | 578,916 → 583,750 | 1.001× [0.997, 1.013] | 7,667 |
| DELETE batch, esecuzione · massimo dei campioni | ms | 1,535 → 1,505 | 0.992× [0.978, 1.008] | 1,293 → 1,280 | 0.981× [0.850, 1.437] | 0,026 |
| INSERT batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch · P50 | ms | 10,939 → 10,604 | 0.978× [0.966, 0.994] | 11,025 → 10,526 | 0.955× [0.937, 0.956] | 10,985 |
| INSERT batch · P95 | ms | 11,980 → 12,066 | 1.007× [0.992, 1.189] | 12,198 → 11,721 | 0.958× [0.926, 1.006] | 11,960 |
| INSERT batch · minimo dei campioni | ms | 9,218 → 9,011 | 0.934× [0.878, 1.012] | 9,430 → 9,042 | 0.976× [0.899, 0.997] | 10,017 |
| INSERT batch · massimo dei campioni | ms | 13,043 → 12,088 | 1.008× [0.867, 1.122] | 12,673 → 12,011 | 0.963× [0.946, 0.968] | 12,043 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, commit e checkpoint · P50 | ms | 10,672 → 10,294 | 0.967× [0.961, 0.994] | 10,782 → 10,272 | 0.953× [0.934, 0.961] | 10,934 |
| INSERT batch, commit e checkpoint · P95 | ms | 11,684 → 11,845 | 1.014× [0.989, 1.195] | 11,985 → 11,433 | 0.951× [0.924, 1.003] | 11,898 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 8,927 → 8,765 | 0.936× [0.871, 1.020] | 9,202 → 8,753 | 0.973× [0.899, 0.990] | 9,974 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 12,800 → 11,849 | 1.006× [0.867, 1.115] | 12,260 → 11,723 | 0.959× [0.944, 0.984] | 11,983 |
| INSERT batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT batch, esecuzione · P50 | µs | 259,250 → 252,937 | 0.987× [0.968, 1.052] | 245,792 → 253,188 | 1.027× [1.023, 1.062] | 57,666 |
| INSERT batch, esecuzione · P95 | µs | 330,125 → 297,791 | 0.891× [0.636, 1.088] | 289,625 → 301 | 1.043× [0.822, 1.057] | 68,250 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 206,625 → 209,750 | 1.015× [0.979, 1.030] | 201,500 → 206,708 | 1.028× [0.978, 1.032] | 22,584 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 350,709 → 367,334 | 1.007× [0.923, 1.064] | 312,083 → 345,625 | 1.107× [0.874, 1.131] | 75,875 |
| UPDATE batch · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch · P50 | ms | 12,704 → 13,244 | 1.051× [1.039, 1.060] | 12,940 → 13,079 | 1.009× [0.986, 1.011] | 11,001 |
| UPDATE batch · P95 | ms | 16,138 → 15,802 | 0.997× [0.979, 1.063] | 15,207 → 15,495 | 1.020× [1.008, 1.026] | 11,930 |
| UPDATE batch · minimo dei campioni | ms | 11,094 → 11,993 | 1.081× [1.055, 1.086] | 11,456 → 11,442 | 0.999× [0.921, 1.043] | 9,908 |
| UPDATE batch · massimo dei campioni | ms | 16,276 → 15,944 | 1.009× [0.729, 1.088] | 16,195 → 15,973 | 0.924× [0.803, 0.986] | 11,973 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, commit e checkpoint · P50 | ms | 11,495 → 12,130 | 1.058× [1.038, 1.068] | 11,757 → 11,768 | 0.995× [0.979, 1.006] | 10,967 |
| UPDATE batch, commit e checkpoint · P95 | ms | 13,782 → 13,575 | 0.998× [0.985, 1.071] | 12,883 → 13,499 | 1.040× [0.982, 1.048] | 11,903 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 10,044 → 10,959 | 1.089× [1.064, 1.091] | 10,419 → 10,525 | 1.012× [0.934, 1.053] | 9,876 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,968 → 13,622 | 1.008× [0.697, 1.052] | 13,882 → 13,619 | 0.981× [0.738, 0.982] | 11,950 |
| UPDATE batch, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE batch, esecuzione · P50 | ms | 1,085 → 1,179 | 1.009× [0.995, 1.112] | 1,057 → 1,155 | 1.056× [1.036, 1.092] | 0,032 |
| UPDATE batch, esecuzione · P95 | ms | 2,316 → 2,324 | 0.991× [0.979, 1.010] | 2,304 → 2,319 | 1.002× [1.002, 1.006] | 0,044 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 901 → 897,458 | 0.995× [0.993, 1.001] | 896,625 → 893,541 | 0.995× [0.988, 0.997] | 13,208 |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,330 → 2,341 | 0.999× [0.994, 1.011] | 2,315 → 2,338 | 1.010× [1.005, 1.010] | 0,081 |
| DELETE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo · P50 | ms | 10,061 → 10,846 | 1.041× [1.039, 1.078] | 10,035 → 9,982 | 0.984× [0.919, 0.998] | 10,985 |
| DELETE singolo · P95 | ms | 11,845 → 11,002 | 0.925× [0.924, 1.006] | 11,963 → 11,954 | 0.996× [0.934, 1.007] | 11,974 |
| DELETE singolo · minimo dei campioni | ms | 8,949 → 8,969 | 1.002× [0.997, 1.110] | 8,889 → 8,878 | 0.999× [0.999, 1.005] | 10,012 |
| DELETE singolo · massimo dei campioni | ms | 11,912 → 11,951 | 1.007× [0.660, 1.008] | 20,319 → 21,922 | 0.991× [0.985, 1.079] | 11,997 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, commit e checkpoint · P50 | ms | 10,030 → 10,792 | 1.041× [1.039, 1.076] | 10,009 → 9,948 | 0.983× [0.920, 0.998] | 10,978 |
| DELETE singolo, commit e checkpoint · P95 | ms | 11,783 → 10,975 | 0.926× [0.925, 1.009] | 11,939 → 11,899 | 0.996× [0.934, 1.008] | 11,970 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 8,897 → 8,938 | 1.005× [0.996, 1.115] | 8,856 → 8,847 | 0.999× [0.999, 1.006] | 10,007 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,889 → 11,891 | 1.006× [0.660, 1.009] | 15,275 → 16,036 | 1.069× [0.963, 1.090] | 11,975 |
| DELETE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| DELETE singolo, esecuzione · P50 | µs | 33,896 → 31,916 | 0.942× [0.836, 0.996] | 30,292 → 30,583 | 1.008× [1.005, 1.023] | 11,167 |
| DELETE singolo, esecuzione · P95 | µs | 63,958 → 60,500 | 0.946× [0.937, 1.009] | 64,667 → 60,666 | 0.934× [0.851, 0.960] | 15,583 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,208 → 22,167 | 0.991× [0.985, 1.025] | 21,708 → 22,208 | 1.015× [1.014, 1.023] | 4 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,066 → 0,061 | 0.917× [0.906, 0.929] | 5,605 → 5,296 | 1.050× [0.803, 1.050] | 0,018 |
| INSERT singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo · P50 | ms | 10,927 → 10,748 | 0.984× [0.971, 0.989] | 10,653 → 10,571 | 0.999× [0.972, 1.032] | 10,992 |
| INSERT singolo · P95 | ms | 12,177 → 11,793 | 0.980× [0.943, 1.031] | 11,323 → 11,543 | 1.023× [0.978, 1.053] | 11,934 |
| INSERT singolo · minimo dei campioni | ms | 9,081 → 9,094 | 1.008× [0.944, 1.269] | 9,168 → 8,380 | 0.914× [0.833, 1.013] | 9,943 |
| INSERT singolo · massimo dei campioni | ms | 12,748 → 12,849 | 1.006× [0.914, 1.028] | 11,698 → 12,676 | 1.101× [0.925, 1.107] | 12,875 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, commit e checkpoint · P50 | ms | 10,873 → 10,697 | 0.984× [0.972, 0.988] | 10,586 → 10,503 | 0.998× [0.972, 1.030] | 10,977 |
| INSERT singolo, commit e checkpoint · P95 | ms | 12,137 → 11,744 | 0.979× [0.947, 1.027] | 11,269 → 11,491 | 1.021× [0.980, 1.055] | 11,927 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,037 → 9,016 | 1.008× [0.942, 1.271] | 9,126 → 8,344 | 0.914× [0.833, 1.014] | 9,928 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 12,683 → 12,791 | 1.007× [0.914, 1.029] | 11,610 → 12,616 | 1.104× [0.924, 1.105] | 12,857 |
| INSERT singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| INSERT singolo, esecuzione · P50 | µs | 50,250 → 43,479 | 0.983× [0.853, 0.986] | 43,354 → 44,312 | 1.022× [0.925, 1.080] | 13,354 |
| INSERT singolo, esecuzione · P95 | µs | 78,083 → 82,542 | 0.971× [0.894, 1.202] | 68,417 → 83,583 | 1.189× [0.967, 1.567] | 16,875 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 29,500 → 30,333 | 1.025× [0.992, 1.085] | 29,125 → 30,667 | 1.048× [1.044, 1.095] | 5,750 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 85,292 → 88,458 | 1.037× [0.947, 1.047] | 84,625 → 88,125 | 1.019× [0.991, 1.213] | 17,416 |
| UPDATE singolo · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo · P50 | ms | 10,444 → 10,544 | 1.036× [0.987, 1.086] | 10,210 → 10,245 | 1.007× [0.957, 1.014] | 11,022 |
| UPDATE singolo · P95 | ms | 11,597 → 12,491 | 1.096× [1.017, 1.119] | 11,513 → 11,993 | 0.992× [0.986, 1.044] | 11,962 |
| UPDATE singolo · minimo dei campioni | ms | 8,866 → 9,071 | 1.023× [1.011, 1.041] | 8,792 → 9,091 | 1.008× [1.007, 1.097] | 10,907 |
| UPDATE singolo · massimo dei campioni | ms | 11,692 → 12,620 | 1.093× [1.006, 1.314] | 11,882 → 12,350 | 0.972× [0.969, 1.074] | 12,012 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 10,387 → 10,481 | 1.038× [0.984, 1.086] | 10,134 → 10,149 | 1.003× [0.954, 1.015] | 11,005 |
| UPDATE singolo, commit e checkpoint · P95 | ms | 11,482 → 12,435 | 1.101× [1.020, 1.120] | 11,424 → 11,892 | 0.993× [0.986, 1.041] | 11,954 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 8,777 → 8,985 | 1.024× [1.010, 1.040] | 8,725 → 9,017 | 1.008× [1.007, 1.101] | 10,881 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 11,604 → 12,540 | 1.096× [1.005, 1.311] | 11,827 → 12,152 | 0.970× [0.967, 1.063] | 11,995 |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE singolo, esecuzione · P50 | µs | 81,604 → 76,938 | 0.999× [0.938, 1.051] | 74,458 → 75,146 | 1.009× [0.986, 1.010] | 19,542 |
| UPDATE singolo, esecuzione · P95 | µs | 109,083 → 89,666 | 0.823× [0.761, 1.262] | 103,875 → 142,917 | 1.376× [1.201, 1.456] | 45 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 55,208 → 56,084 | 0.997× [0.966, 1.104] | 53,375 → 55,500 | 1.055× [1.032, 1.076] | 7,792 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 121,959 → 118,750 | 0.919× [0.671, 1.287] | 145,584 → 146,209 | 1.004× [0.950, 1.408] | 54,125 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 14,312 → 16,500 | 1.145× [1.092, 1.170] | 16,703 → 18,125 | 1.085× [1.077, 1.145] | 0,133 |
| File principale | MiB | 14,141 → 16,016 | 1.133× [1.133, 1.133] | 15,859 → 17,750 | 1.119× [1.119, 1.119] | 0,133 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,345 → 1,241 | 0.922× [0.922, 0.922] | 1,332 → 1,239 | 0.930× [0.930, 0.930] | 26,088 |
| Potenza media attribuita | W | 0,1049 → 0,1169 | 1.127× [0.957, 1.171] | 0,1304 → 0,1306 | 1.001× [0.940, 1.104] | 0,0083 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.615 → 1.547 | 0.972× [0.957, 0.977] | 1.602 → 1.546 | 0.964× [0.964, 0.971] | 1.525 |
| CPU di sistema | ms | 108,059 → 100,768 | 0.929× [0.915, 0.987] | 97,846 → 102,119 | 1.036× [0.992, 1.129] | 59,165 |
| CPU totale | ms | 366,967 → 353,613 | 0.975× [0.923, 0.997] | 349,090 → 355,363 | 1.024× [0.990, 1.071] | 69,341 |
| CPU utente | ms | 258,908 → 252,845 | 0.971× [0.921, 1.036] | 250,776 → 249,542 | 1.019× [0.988, 1.049] | 10,516 |
| Occupazione CPU del processo | % | 23,70 → 22,44 | 0.953× [0.937, 0.991] | 22,54 → 23,59 | 1.034× [1.020, 1.073] | 5,17 |
| RSS corrente a fine telemetria | MiB | 12,109 → 12,125 | 1.003× [1.001, 1.014] | 12,531 → 12,438 | 0.992× [0.985, 1.005] | 8,719 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 19,023 → 19,875 | 1.045× [1.045, 1.045] | 21,125 → 21,984 | 1.041× [1.041, 1.041] | 3,465 |
| Velocità di scrittura attribuita | MiB/s | 12,286 → 12,680 | 1.038× [1.021, 1.060] | 13,803 → 14,515 | 1.052× [1.042, 1.072] | 2,592 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 162,373 → 184,123 | 1.153× [0.963, 1.154] | 199,538 → 197,749 | 0.991× [0.939, 1.071] | 11,040 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 174 → 185 | 1.063× [1.029, 1.099] | 184 → 182 | 0.983× [0.953, 1.038] | 124 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 12,109 → 12,125 | 1.003× [1.001, 1.014] | 12,531 → 12,438 | 0.992× [0.985, 1.005] | 8,719 |
| Intervallo wall della telemetria | s | 1,548 → 1,567 | 1.006× [0.985, 1.023] | 1,530 → 1,515 | 0.990× [0.970, 0.998] | 1,337 |

### Operazioni CRUD durevoli — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 86,22 → 99,72 | 1.161× [1.020, 1.176] | 86,80 → 87,45 | 1.035× [0.910, 1.295] | 107,30 |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 1.629,73 → 1.641,85 | 1.007× [0.997, 1.010] | 1.632,06 → 1.625,50 | 0.996× [0.989, 1.001] | 106.982,38 |
| DELETE batch · frequenza di servizio | op/s | 81,88 → 94,01 | 1.153× [1.019, 1.167] | 82,42 → 82,99 | 1.033× [0.914, 1.275] | 107,19 |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 89,35 → 97,02 | 1.098× [1.058, 1.349] | 87,85 → 91,94 | 1.015× [0.933, 1.163] | 104,64 |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 4.457,66 → 4.413,38 | 0.994× [0.987, 0.999] | 4.401,52 → 4.339,44 | 0.986× [0.982, 1.004] | 23.960,13 |
| INSERT batch · frequenza di servizio | op/s | 87,57 → 94,93 | 1.096× [1.056, 1.339] | 86,10 → 90,06 | 1.014× [0.934, 1.160] | 104,30 |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 77,02 → 85,21 | 1.106× [1.016, 1.112] | 82,99 → 85,70 | 1.063× [0.908, 1.101] | 98,09 |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 1.072,37 → 1.081,36 | 1.009× [0.988, 1.013] | 1.070,30 → 1.059,18 | 0.993× [0.986, 1.003] | 42.882,87 |
| UPDATE batch · frequenza di servizio | op/s | 71,90 → 78,91 | 1.097× [1.015, 1.105] | 77,00 → 79,37 | 1.058× [0.914, 1.093] | 97,85 |
| Consolidamento | ms | 0 → 0 | — | 64,908 → 71,645 | 1.084× [1.043, 1.154] | 0 |
| Commit in preparazione | ms | 49,904 → 56,723 | 1.088× [1.069, 1.137] | 47,289 → 59,474 | 1.258× [1.219, 1.356] | 11,475 |
| Caricamento in preparazione | ms | 21,446 → 21,605 | 1.003× [0.991, 1.012] | 20,930 → 21,141 | 1.010× [1.009, 1.033] | 47,950 |
| Preparazione | ms | 92,876 → 92,087 | 0.952× [0.943, 0.992] | 152,426 → 164,397 | 1.086× [1.026, 1.102] | 68,825 |
| Apertura e schema in preparazione | ms | 21,811 → 13,605 | 0.608× [0.576, 0.642] | 20,216 → 13,632 | 0.707× [0.469, 0.709] | 9,168 |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 97,39 → 104,88 | 1.104× [0.992, 1.111] | 42,79 → 43,06 | 1.025× [0.987, 1.063] | 83,54 |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 38.135,43 → 38.730,17 | 1.016× [0.957, 1.090] | 68,48 → 63,71 | 0.930× [0.909, 0.997] | 114.107,49 |
| DELETE singolo · frequenza di servizio | op/s | 97,13 → 104,59 | 1.104× [0.992, 1.111] | 26,33 → 25,62 | 1.001× [0.964, 1.014] | 83,47 |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 100,17 → 98,12 | 1.007× [0.980, 1.062] | 92,30 → 95,17 | 0.982× [0.889, 1.088] | 86,07 |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 25.432,57 → 25.087,18 | 0.969× [0.947, 1.241] | 26.996,38 → 25.936,52 | 1.014× [0.926, 1.048] | 180.007,20 |
| INSERT singolo · frequenza di servizio | op/s | 99,78 → 97,74 | 1.007× [0.980, 1.063] | 91,99 → 94,82 | 0.982× [0.890, 1.088] | 86,03 |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 87,98 → 99,46 | 1.058× [0.989, 1.161] | 88,83 → 93,42 | 1.039× [1.009, 1.081] | 84,47 |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 10.831,97 → 10.658,78 | 1.001× [0.950, 1.002] | 10.603,82 → 9.541,47 | 1.037× [0.838, 1.092] | 94.864,66 |
| UPDATE singolo · frequenza di servizio | op/s | 87,26 → 98,57 | 1.057× [0.989, 1.160] | 88,10 → 92,51 | 1.040× [1.007, 1.080] | 84,37 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| DELETE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch · P50 | ms | 11,920 → 10,903 | 0.912× [0.911, 0.925] | 11,834 → 11,785 | 0.944× [0.924, 0.998] | 11,004 |
| DELETE batch · minimo dei campioni | ms | 11,767 → 10,035 | 0.853× [0.837, 0.983] | 11,766 → 11,785 | 0.997× [0.479, 1.003] | 4,981 |
| DELETE batch · massimo dei campioni | ms | 12,796 → 11,004 | 0.856× [0.812, 1.037] | 12,789 → 12,331 | 0.964× [0.935, 1.271] | 11,989 |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, commit e checkpoint · P50 | ms | 11,311 → 10,293 | 0.907× [0.907, 0.922] | 11,218 → 11,176 | 0.941× [0.919, 0.998] | 10,995 |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 11,154 → 9,429 | 0.845× [0.828, 0.981] | 11,158 → 11,160 | 0.997× [0.449, 1.003] | 4,969 |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 12,178 → 10,392 | 0.849× [0.804, 1.038] | 12,170 → 11,716 | 0.963× [0.932, 1.285] | 11,979 |
| DELETE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE batch, esecuzione · P50 | µs | 613,459 → 610,250 | 0.995× [0.992, 1.006] | 613,708 → 614,709 | 1.001× [0.997, 1.012] | 8,584 |
| DELETE batch, esecuzione · minimo dei campioni | µs | 609,459 → 604,375 | 0.992× [0.990, 0.993] | 607,125 → 609,958 | 1.006× [0.992, 1.009] | 7,292 |
| DELETE batch, esecuzione · massimo dei campioni | µs | 617,625 → 611,875 | 0.990× [0.988, 1.014] | 619,250 → 624,792 | 1.009× [1.003, 1.014] | 12,166 |
| INSERT batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch · P50 | ms | 11,477 → 10,752 | 0.914× [0.867, 0.992] | 11,391 → 11,494 | 0.987× [0.864, 1.170] | 11,943 |
| INSERT batch · minimo dei campioni | ms | 10,888 → 9,985 | 0.914× [0.460, 0.928] | 10,653 → 10,008 | 1.024× [0.901, 1.063] | 4,890 |
| INSERT batch · massimo dei campioni | ms | 11,894 → 10,848 | 0.911× [0.893, 0.923] | 12,800 → 11,775 | 0.919× [0.828, 1.026] | 11,970 |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, commit e checkpoint · P50 | ms | 11,250 → 10,510 | 0.912× [0.864, 0.990] | 11,166 → 11,272 | 0.986× [0.861, 1.174] | 11,913 |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 10,657 → 9,770 | 0.911× [0.448, 0.927] | 10,405 → 9,785 | 1.025× [0.900, 1.063] | 4,851 |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 11,671 → 10,628 | 0.910× [0.890, 0.922] | 12,577 → 11,549 | 0.918× [0.825, 1.025] | 11,947 |
| INSERT batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT batch, esecuzione · P50 | µs | 225 → 225,459 | 0.997× [0.995, 1.002] | 224,125 → 226,041 | 1.000× [0.981, 1.020] | 29,125 |
| INSERT batch, esecuzione · minimo dei campioni | µs | 220,416 → 218,750 | 1.011× [0.973, 1.014] | 221,917 → 222 | 1.004× [1.000, 1.012] | 22,667 |
| INSERT batch, esecuzione · massimo dei campioni | µs | 231,208 → 232,875 | 1.007× [0.990, 1.071] | 232,833 → 239,042 | 1.050× [0.965, 1.054] | 78,958 |
| UPDATE batch · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch · P50 | ms | 13,669 → 12,542 | 0.918× [0.907, 0.958] | 13,065 → 12,386 | 0.939× [0.934, 1.077] | 11,067 |
| UPDATE batch · minimo dei campioni | ms | 13,604 → 12,375 | 0.910× [0.840, 0.999] | 12,177 → 11,283 | 0.861× [0.846, 1.118] | 6,680 |
| UPDATE batch · massimo dei campioni | ms | 13,960 → 13,418 | 0.986× [0.889, 0.998] | 13,712 → 14,130 | 1.030× [0.960, 1.093] | 12,002 |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, commit e checkpoint · P50 | ms | 12,724 → 11,624 | 0.914× [0.901, 0.958] | 12,150 → 11,471 | 0.935× [0.925, 1.081] | 11,054 |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 12,683 → 11,456 | 0.903× [0.828, 0.999] | 11,210 → 10,365 | 0.854× [0.835, 1.134] | 6,665 |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 13,044 → 12,476 | 0.982× [0.882, 0.998] | 12,788 → 13,168 | 1.030× [0.956, 1.094] | 11,977 |
| UPDATE batch, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE batch, esecuzione · P50 | µs | 931,750 → 920,292 | 0.988× [0.985, 1.014] | 923,917 → 936,167 | 1.014× [0.993, 1.023] | 15,625 |
| UPDATE batch, esecuzione · minimo dei campioni | µs | 920,792 → 918,083 | 0.997× [0.988, 1.009] | 917,750 → 923,333 | 1.011× [0.996, 1.020] | 13,208 |
| UPDATE batch, esecuzione · massimo dei campioni | µs | 942,083 → 940,875 | 0.999× [0.978, 1.013] | 965,333 → 961,209 | 1.001× [0.989, 1.009] | 41,750 |
| DELETE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo · P50 | ms | 9,932 → 9,007 | 0.896× [0.889, 1.020] | 9,889 → 10,474 | 1.086× [1.002, 1.157] | 11,982 |
| DELETE singolo · minimo dei campioni | ms | 9,857 → 8,888 | 0.898× [0.799, 1.120] | 9,854 → 8,760 | 0.872× [0.811, 1.105] | 11,971 |
| DELETE singolo · massimo dei campioni | ms | 11,821 → 10,901 | 0.922× [0.922, 1.003] | 94,181 → 96,463 | 1.003× [0.958, 1.065] | 12,000 |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, commit e checkpoint · P50 | ms | 9,909 → 8,983 | 0.895× [0.889, 1.019] | 9,863 → 10,445 | 1.087× [1.002, 1.157] | 11,977 |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 9,835 → 8,864 | 0.898× [0.798, 1.121] | 9,831 → 8,734 | 0.871× [0.811, 1.105] | 11,954 |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 11,790 → 10,872 | 0.922× [0.921, 1.003] | 50,422 → 49,097 | 0.924× [0.919, 1.055] | 11,994 |
| DELETE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| DELETE singolo, esecuzione · P50 | µs | 25,375 → 24,292 | 0.957× [0.876, 1.119] | 24,625 → 26,250 | 1.125× [0.898, 1.186] | 5,208 |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 22,167 → 23,250 | 1.043× [1.000, 1.098] | 22,875 → 23,250 | 1.016× [0.995, 1.024] | 4 |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 0,031 → 0,029 | 0.951× [0.870, 0.996] | 43,759 → 47,041 | 1.075× [1.003, 1.100] | 0,017 |
| INSERT singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo · P50 | ms | 10,011 → 9,706 | 0.888× [0.866, 0.983] | 10,873 → 9,977 | 1.068× [0.822, 1.118] | 11,927 |
| INSERT singolo · minimo dei campioni | ms | 9,420 → 8,951 | 0.939× [0.908, 1.177] | 10,849 → 9,959 | 0.991× [0.773, 1.121] | 10,956 |
| INSERT singolo · massimo dei campioni | ms | 10,475 → 11,248 | 0.992× [0.985, 1.165] | 10,891 → 11,716 | 1.132× [0.996, 1.162] | 11,990 |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, commit e checkpoint · P50 | ms | 9,981 → 9,668 | 0.888× [0.867, 0.982] | 10,841 → 9,944 | 1.068× [0.821, 1.119] | 11,921 |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 9,359 → 8,917 | 0.942× [0.908, 1.179] | 10,812 → 9,926 | 0.991× [0.773, 1.121] | 10,950 |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 10,429 → 11,189 | 0.992× [0.983, 1.166] | 10,848 → 11,682 | 1.133× [0.996, 1.163] | 11,984 |
| INSERT singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| INSERT singolo, esecuzione · P50 | µs | 42,667 → 34,292 | 0.804× [0.721, 1.095] | 36,500 → 34,542 | 0.929× [0.893, 1.062] | 5,500 |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 30 → 31,791 | 1.033× [1.007, 1.061] | 32,708 → 33,625 | 1.028× [0.991, 1.084] | 5,083 |
| INSERT singolo, esecuzione · massimo dei campioni | µs | 47,750 → 47,875 | 1.003× [0.756, 1.291] | 43,500 → 49,292 | 0.975× [0.961, 1.133] | 7,208 |
| UPDATE singolo · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo · P50 | ms | 11,701 → 10,444 | 0.898× [0.825, 0.998] | 11,609 → 10,408 | 0.894× [0.883, 0.901] | 11,234 |
| UPDATE singolo · minimo dei campioni | ms | 10,456 → 9,513 | 1.003× [0.903, 1.055] | 10,251 → 10,078 | 1.016× [0.835, 1.129] | 11,038 |
| UPDATE singolo · massimo dei campioni | ms | 12,221 → 10,657 | 0.944× [0.863, 0.985] | 12,227 → 12,461 | 1.056× [0.907, 1.061] | 12,541 |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, commit e checkpoint · P50 | ms | 11,646 → 10,383 | 0.897× [0.824, 1.007] | 11,439 → 10,349 | 0.903× [0.883, 0.907] | 11,221 |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 10,291 → 9,437 | 1.013× [0.912, 1.045] | 10,187 → 10,020 | 1.003× [0.845, 1.130] | 11,028 |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 12,163 → 10,496 | 0.933× [0.854, 0.985] | 12,170 → 12,266 | 1.044× [0.899, 1.061] | 12,525 |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| UPDATE singolo, esecuzione · P50 | µs | 58,500 → 60,500 | 1.034× [0.984, 1.037] | 60,583 → 60,750 | 0.988× [0.951, 1.033] | 10,416 |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 55,500 → 56,459 | 1.013× [1.011, 1.031] | 56,084 → 57,875 | 1.032× [0.976, 1.067] | 7,458 |
| UPDATE singolo, esecuzione · massimo dei campioni | µs | 163,167 → 159,875 | 0.980× [0.979, 1.084] | 167,875 → 193,958 | 0.926× [0.870, 1.338] | 13,750 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 9,766 → 10,047 | 1.029× [1.029, 1.029] | 25,828 → 26,094 | 1.010× [1.010, 1.010] | 1,195 |
| File principale | MiB | 9,766 → 10,047 | 1.029× [1.029, 1.029] | 25,828 → 26,094 | 1.010× [1.010, 1.010] | 1,195 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0,317 → 0,323 | 1.020× [1.020, 1.020] | 1,183 → 1,177 | 0.995× [0.995, 0.995] | 0,399 |
| Potenza media attribuita | W | 0,6967 → 0,7325 | 1.056× [1.042, 1.062] | 0,7957 → 0,8302 | 1.031× [1.005, 1.060] | 0,0488 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 239 → 236 | 1.000× [0.983, 1.000] | 289 → 265 | 0.917× [0.901, 0.924] | 222 |
| CPU di sistema | ms | 20,521 → 19,460 | 0.958× [0.917, 0.982] | 37,348 → 38,393 | 1.004× [0.878, 1.090] | 7,185 |
| CPU totale | ms | 175,413 → 175,127 | 0.997× [0.980, 1.001] | 255,844 → 258,648 | 1.004× [0.985, 1.026] | 24,483 |
| CPU utente | ms | 155,417 → 155,898 | 0.998× [0.988, 1.006] | 218,496 → 220,093 | 1.004× [1.004, 1.015] | 17,511 |
| Occupazione CPU del processo | % | 48,94 → 50,88 | 1.043× [1.034, 1.050] | 57,33 → 57,36 | 1.017× [0.989, 1.040] | 11,45 |
| RSS corrente a fine telemetria | MiB | 25,891 → 25,969 | 1.003× [0.998, 1.007] | 26,078 → 26,156 | 1.003× [0.998, 1.010] | 23,672 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 3,098 → 3,250 | 1.049× [1.049, 1.049] | 30,551 → 30,703 | 1.005× [1.005, 1.005] | 0,477 |
| Velocità di scrittura attribuita | MiB/s | 8,650 → 9,441 | 1.100× [1.088, 1.117] | 68,460 → 68,087 | 0.996× [0.990, 1.061] | 2,223 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 249,684 → 252,150 | 1.005× [0.992, 1.013] | 355,083 → 358,647 | 1.014× [1.004, 1.047] | 10,325 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 800 → 810 | 1.012× [0.995, 1.027] | 792 → 796 | 1.005× [0.988, 1.023] | 991 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 25,891 → 25,969 | 1.003× [0.998, 1.007] | 26,078 → 26,156 | 1.003× [0.998, 1.010] | 23,672 |
| Intervallo wall della telemetria | ms | 358,104 → 344,229 | 0.953× [0.939, 0.964] | 446,256 → 450,938 | 1.009× [0.947, 1.015] | 214,352 |

### Recupero dopo perdita del processo — 1.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 6,630 |
| Preparazione e interruzione del processo figlio | ms | 40,169 → 34,717 | 0.856× [0.825, 0.874] | 50,145 → 40,869 | 0.804× [0.777, 0.874] | 25,113 |
| Riapertura | ms | 0,281 → 12,362 | 45.046× [43.915, 47.459] | 0,275 → 11,529 | 41.948× [39.370, 50.825] | 0,563 |
| Preparazione | ms | 40,169 → 34,717 | 0.856× [0.825, 0.874] | 50,145 → 40,869 | 0.804× [0.777, 0.874] | 25,113 |
| Verifica dei risultati | µs | 280,334 → 276,333 | 1.010× [0.957, 1.032] | 337,792 → 343,125 | 1.016× [0.991, 1.062] | 180,625 |
| Durata totale del recupero nel processo padre | ms | 0,577 → 12,662 | 22.246× [21.931, 23.676] | 0,629 → 11,898 | 18.923× [18.097, 22.944] | 7,714 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 608 | 1.027× [1.027, 1.027] | 20 |
| File principale prima della riapertura | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 608 | 1.027× [1.027, 1.027] | 20 |
| File principale | KiB | 368 → 368 | 1.000× [1.000, 1.000] | 592 → 608 | 1.027× [1.027, 1.027] | 20 |
| Picco RSS | MiB | 6,984 → 7,016 | 1.004× [1.002, 1.007] | 7,219 → 7,219 | 1.000× [0.998, 1.002] | 6,719 |
| WAL prima della riapertura | KiB | 0 → 32 | — | 0 → 32 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0,391 | — | 0 → 0,237 | — | 3,200 |
| Potenza media attribuita | W | 0 → 0,0351 | — | 0 → 0,0371 | — | 0,1328 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 15 | — | 0 → 15 | — | 11 |
| CPU di sistema | µs | 318 → 546 | 1.717× [1.635, 1.725] | 338 → 562 | 1.653× [1.626, 1.757] | 769 |
| CPU totale | ms | 0,584 → 0,850 | 1.447× [1.438, 1.481] | 0,637 → 0,911 | 1.430× [1.416, 1.484] | 1,094 |
| CPU utente | µs | 260 → 305 | 1.183× [1.125, 1.192] | 297 → 349 | 1.178× [1.175, 1.183] | 320 |
| Occupazione CPU del processo | % | 101,52 → 6,67 | 0.066× [0.061, 0.067] | 101,31 → 7,66 | 0.076× [0.065, 0.078] | 14,93 |
| RSS corrente a fine telemetria | MiB | 6,984 → 7,016 | 1.004× [1.002, 1.007] | 7,219 → 7,219 | 1.000× [0.998, 1.002] | 6,703 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 2,026 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 144 | — | 0 → 144 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 11,106 | — | 0 → 11,819 | — | 8,102 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | µJ | 0 → 443,232 | — | 0 → 441,972 | — | 979,143 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 98 → 99 | 1.010× [1.000, 1.010] | 113 → 112 | 0.991× [0.982, 1.009] | 85 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 6,984 → 7,016 | 1.004× [1.002, 1.007] | 7,219 → 7,219 | 1.000× [0.998, 1.002] | 6,719 |
| Intervallo wall della telemetria | ms | 0,577 → 12,662 | 22.246× [21.931, 23.676] | 0,629 → 11,898 | 18.923× [18.097, 22.944] | 7,714 |

### Recupero dopo perdita del processo — 10.000 righe (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Checkpoint | ms | 0 → 0 | — | 0 → 0 | — | 7,327 |
| Preparazione e interruzione del processo figlio | ms | 47,549 → 42,889 | 0.927× [0.899, 0.937] | 53,126 → 56,962 | 0.981× [0.878, 1.080] | 31,795 |
| Riapertura | ms | 0,277 → 11,829 | 39.918× [39.132, 49.345] | 0,294 → 15,843 | 49.548× [47.094, 64.707] | 0,566 |
| Preparazione | ms | 47,549 → 42,889 | 0.927× [0.899, 0.937] | 53,126 → 56,962 | 0.981× [0.878, 1.080] | 31,795 |
| Verifica dei risultati | ms | 1,596 → 1,701 | 1.026× [1.015, 1.066] | 1,967 → 1,997 | 0.991× [0.972, 1.064] | 1,609 |
| Durata totale del recupero nel processo padre | ms | 1,904 → 13,489 | 7.086× [6.560, 7.775] | 2,262 → 17,891 | 8.015× [6.834, 9.078] | 9,761 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2,016 | 1.008× [1.008, 1.008] | 0,121 |
| File principale prima della riapertura | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2,016 | 1.008× [1.008, 1.008] | 0,121 |
| File principale | MiB | 1,031 → 1,031 | 1.000× [1.000, 1.000] | 2 → 2,016 | 1.008× [1.008, 1.008] | 0,121 |
| Picco RSS | MiB | 8,375 → 8,391 | 1.004× [1.000, 1.004] | 8,609 → 8,609 | 1.002× [1.000, 1.002] | 8,203 |
| WAL prima della riapertura | KiB | 0 → 32 | — | 0 → 32 | — | 4,055 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0,136 | — | 0 → 0,070 | — | 0,516 |
| Potenza media attribuita | W | 0 → 0,0335 | — | 0 → 0,0250 | — | 0,2966 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 16 | — | 0 → 15 | — | 11 |
| CPU di sistema | µs | 466 → 754 | 1.618× [1.617, 1.689] | 632 → 816 | 1.305× [1.265, 1.435] | 934 |
| CPU totale | ms | 1,913 → 2,290 | 1.182× [1.154, 1.220] | 2,271 → 2,583 | 1.112× [1.108, 1.160] | 2,481 |
| CPU utente | ms | 1,447 → 1,508 | 1.042× [0.996, 1.079] | 1,687 → 1,767 | 1.047× [1.037, 1.070] | 1,561 |
| Occupazione CPU del processo | % | 100,49 → 16,77 | 0.167× [0.148, 0.186] | 100,44 → 14,55 | 0.145× [0.122, 0.162] | 25,62 |
| RSS corrente a fine telemetria | MiB | 8,375 → 8,391 | 1.004× [1.000, 1.004] | 8,609 → 8,609 | 1.002× [1.000, 1.002] | 8,172 |
| Byte letti attribuiti dal sistema | KiB | 0 → 0 | — | 0 → 0 | — | 16 |
| Velocità di lettura attribuita | MiB/s | 0 → 0 | — | 0 → 0 | — | 1,601 |
| Byte scritti attribuiti dal sistema | KiB | 0 → 144 | — | 0 → 144 | — | 64 |
| Velocità di scrittura attribuita | MiB/s | 0 → 10,425 | — | 0 → 7,860 | — | 6,403 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 0 → 0,452 | — | 0 → 0,460 | — | 2,906 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 187 → 187 | 1.005× [0.995, 1.005] | 202 → 201 | 1.000× [0.995, 1.000] | 179 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 8,375 → 8,391 | 1.004× [1.000, 1.004] | 8,609 → 8,609 | 1.002× [1.000, 1.002] | 8,203 |
| Intervallo wall della telemetria | ms | 1,904 → 13,489 | 7.086× [6.560, 7.775] | 2,262 → 17,891 | 8.015× [6.834, 9.078] | 9,761 |

### Interrogazioni analitiche — 1.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,956 → 13,989 | 1.163× [1.101, 1.170] | 0 |
| Scansione completa · frequenza di servizio | op/s | 9.225,81 → 9.044,15 | 0.982× [0.980, 0.989] | 6.716,39 → 6.637,16 | 0.984× [0.972, 1.003] | 8.938,71 |
| JOIN e aggregazione · frequenza di servizio | op/s | 7.452,37 → 7.296,18 | 0.984× [0.973, 0.998] | 5.895,87 → 5.867,25 | 0.985× [0.975, 1.008] | 5.327,59 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 4.897,36 → 4.955,35 | 0.995× [0.993, 1.017] | 4.189,21 → 4.108,46 | 0.987× [0.974, 0.998] | 4.519,14 |
| Commit in preparazione | ms | 11,663 → 15,386 | 1.324× [1.225, 1.409] | 10,635 → 16,265 | 1.457× [1.278, 1.529] | 8,526 |
| Caricamento in preparazione | ms | 1,498 → 1,509 | 0.989× [0.975, 1.062] | 1,573 → 1,514 | 0.959× [0.953, 0.965] | 0,530 |
| Preparazione | ms | 54,819 → 37,970 | 0.693× [0.669, 0.718] | 67,114 → 52,009 | 0.785× [0.734, 0.814] | 26,274 |
| Apertura e schema in preparazione | ms | 40,770 → 21,110 | 0.519× [0.470, 0.530] | 41,565 → 20,235 | 0.484× [0.472, 0.510] | 17,329 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 23.890,10 → 23.501,76 | 0.989× [0.962, 0.998] | 15.254,58 → 15.290,04 | 1.002× [0.981, 1.019] | 48.289,70 |
| Funzione finestra di rango · frequenza di servizio | op/s | 12.054,85 → 11.800,56 | 0.984× [0.970, 0.990] | 9.065,49 → 8.968,94 | 0.979× [0.978, 0.992] | 10.579,67 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Scansione completa · P50 | µs | 104,271 → 104,688 | 1.010× [1.002, 1.011] | 143,458 → 143,438 | 1.006× [0.997, 1.014] | 110,688 |
| Scansione completa · P95 | µs | 108,250 → 111,083 | 1.026× [0.981, 1.053] | 148,333 → 154,250 | 1.040× [0.985, 1.081] | 115,583 |
| Scansione completa · minimo dei campioni | µs | 102,459 → 103,750 | 1.013× [0.998, 1.017] | 141,167 → 141,167 | 1.008× [0.991, 1.014] | 108,042 |
| Scansione completa · massimo dei campioni | µs | 189,042 → 203,625 | 1.088× [1.077, 1.096] | 260,250 → 265,250 | 1.005× [0.977, 1.184] | 141,042 |
| JOIN e aggregazione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN e aggregazione · P50 | µs | 126,708 → 126,979 | 1.007× [0.998, 1.028] | 160,166 → 160,479 | 0.999× [0.991, 1.019] | 186 |
| JOIN e aggregazione · P95 | µs | 139,125 → 138,042 | 0.999× [0.969, 1.012] | 170,583 → 173,084 | 1.024× [0.909, 1.051] | 193,667 |
| JOIN e aggregazione · minimo dei campioni | µs | 125,417 → 125,542 | 1.008× [0.997, 1.021] | 157,250 → 157,125 | 0.999× [0.985, 1.019] | 184,583 |
| JOIN e aggregazione · massimo dei campioni | µs | 258,583 → 261,416 | 1.131× [1.005, 1.151] | 322,792 → 338,625 | 1.055× [1.049, 1.076] | 216,625 |
| Ordinamento non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Ordinamento non indicizzato · P50 | µs | 199,500 → 196,980 | 1.008× [0.968, 1.009] | 234,083 → 239,792 | 1.023× [1.001, 1.038] | 219,770 |
| Ordinamento non indicizzato · P95 | µs | 220,083 → 216,833 | 0.985× [0.958, 0.996] | 260,542 → 257,875 | 0.990× [0.987, 1.008] | 226,625 |
| Ordinamento non indicizzato · minimo dei campioni | µs | 197,542 → 194,500 | 0.998× [0.975, 1.010] | 231,209 → 235,625 | 1.016× [1.013, 1.032] | 216,750 |
| Ordinamento non indicizzato · massimo dei campioni | µs | 238,833 → 244,917 | 1.019× [0.942, 1.032] | 286,667 → 289,042 | 0.979× [0.976, 1.023] | 256,167 |
| JOIN di tre tabelle · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| JOIN di tre tabelle · P50 | µs | 38,375 → 39,146 | 0.992× [0.982, 1.035] | 60,062 → 60,376 | 1.005× [0.998, 1.016] | 18,562 |
| JOIN di tre tabelle · P95 | µs | 47,792 → 59,709 | 1.243× [1.014, 1.305] | 71,791 → 73,250 | 1.073× [0.989, 1.074] | 28,708 |
| JOIN di tre tabelle · minimo dei campioni | µs | 33,708 → 33,958 | 1.002× [0.998, 1.007] | 55,542 → 54,750 | 0.986× [0.986, 0.992] | 18,125 |
| JOIN di tre tabelle · massimo dei campioni | µs | 103,291 → 106,542 | 0.992× [0.948, 1.034] | 166,583 → 155,375 | 0.958× [0.919, 1.014] | 39,541 |
| Funzione finestra di rango · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Funzione finestra di rango · P50 | µs | 81,062 → 82,312 | 1.016× [0.997, 1.024] | 107,938 → 108,854 | 1.017× [1.004, 1.029] | 90,938 |
| Funzione finestra di rango · P95 | µs | 89,792 → 93,209 | 1.033× [0.981, 1.115] | 116,208 → 118,542 | 1.016× [1.013, 1.179] | 104,917 |
| Funzione finestra di rango · minimo dei campioni | µs | 80,166 → 81,417 | 1.016× [0.996, 1.018] | 106,625 → 107,583 | 1.013× [1.007, 1.029] | 90,125 |
| Funzione finestra di rango · massimo dei campioni | µs | 101,791 → 106,375 | 1.036× [0.989, 1.108] | 133,917 → 139,750 | 1.044× [0.992, 1.103] | 133,542 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 0,562 → 0,594 | 1.056× [1.056, 1.056] | 1 → 1,047 | 1.047× [1.047, 1.047] | 0,027 |
| File principale | MiB | 0,562 → 0,594 | 1.056× [1.056, 1.056] | 1 → 1,047 | 1.047× [1.047, 1.047] | 0,027 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 0 → 0 | — | 0 → 0 | — | 0 |
| Potenza media attribuita | W | 1,1656 → 1,1332 | 0.980× [0.960, 0.986] | 0,8522 → 0,8364 | 0.981× [0.953, 0.981] | 0,9790 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| CPU di sistema | ms | 0,779 → 0,777 | 1.063× [0.989, 1.074] | 1,411 → 1,426 | 1.014× [0.991, 1.046] | 0,250 |
| CPU totale | ms | 12,547 → 12,779 | 1.015× [1.012, 1.027] | 15,855 → 15,995 | 1.012× [1.009, 1.028] | 13,921 |
| CPU utente | ms | 11,831 → 11,951 | 1.017× [1.008, 1.024] | 14,424 → 14,575 | 1.012× [1.010, 1.026] | 13,673 |
| Occupazione CPU del processo | % | 100,05 → 100,07 | 1.000× [1.000, 1.000] | 100,06 → 100,09 | 1.000× [1.000, 1.001] | 100,05 |
| RSS corrente a fine telemetria | MiB | 9,750 → 9,781 | 1.006× [0.995, 1.008] | 10 → 10,109 | 1.011× [0.998, 1.024] | 7,172 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di scrittura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 14,601 → 14,471 | 0.995× [0.986, 0.997] | 13,499 → 13,363 | 0.990× [0.978, 0.992] | 13,672 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 84 → 87 | 1.013× [0.989, 1.048] | 88 → 85 | 0.966× [0.857, 1.130] | 32 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 9,750 → 9,781 | 1.006× [0.995, 1.008] | 10 → 10,109 | 1.011× [0.998, 1.024] | 7,172 |
| Intervallo wall della telemetria | ms | 12,541 → 12,770 | 1.015× [1.011, 1.027] | 15,846 → 15,982 | 1.012× [1.008, 1.027] | 13,913 |

### Interrogazioni analitiche — 10.000 righe, 8 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 16,016 → 16,030 | 0.941× [0.894, 1.263] | 0 |
| Scansione completa · frequenza di servizio | op/s | 1.017,49 → 1.003,12 | 0.992× [0.986, 0.997] | 813,00 → 787,93 | 0.984× [0.958, 1.004] | 904,27 |
| JOIN e aggregazione · frequenza di servizio | op/s | 372,59 → 373,96 | 1.004× [0.991, 1.006] | 341,20 → 349,16 | 1.016× [1.015, 1.023] | 544,47 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 369,50 → 370,19 | 0.996× [0.991, 1.013] | 338,94 → 337,59 | 0.991× [0.984, 1.012] | 407,38 |
| Commit in preparazione | ms | 15,782 → 26,658 | 1.761× [1.689, 1.866] | 15,467 → 23,718 | 1.533× [1.429, 1.760] | 7,196 |
| Caricamento in preparazione | ms | 3,686 → 3,633 | 0.986× [0.900, 1.038] | 3,856 → 3,705 | 0.971× [0.961, 0.980] | 4,754 |
| Preparazione | ms | 61,949 → 47,998 | 0.818× [0.775, 0.826] | 75,420 → 65,420 | 0.842× [0.801, 0.912] | 28,182 |
| Apertura e schema in preparazione | ms | 42,480 → 17,706 | 0.429× [0.417, 0.477] | 41,123 → 20,634 | 0.509× [0.467, 0.527] | 15,958 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 16.069,61 → 16.088,52 | 1.001× [0.949, 1.118] | 11.683,76 → 12.131,95 | 1.038× [1.027, 1.078] | 42.049,71 |
| Funzione finestra di rango · frequenza di servizio | op/s | 10.904,77 → 11.065,65 | 0.995× [0.989, 1.048] | 8.532,92 → 8.461,14 | 0.982× [0.977, 1.014] | 9.989,07 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Scansione completa · P50 | ms | 0,956 → 0,967 | 1.010× [1.001, 1.012] | 1,191 → 1,230 | 1.034× [0.983, 1.035] | 1,090 |
| Scansione completa · minimo dei campioni | ms | 0,936 → 0,950 | 1.003× [0.990, 1.014] | 1,170 → 1,218 | 1.041× [1.032, 1.041] | 1,073 |
| Scansione completa · massimo dei campioni | ms | 1,193 → 1,221 | 1.020× [0.985, 1.023] | 1,544 → 1,543 | 0.993× [0.939, 1.033] | 1,225 |
| JOIN e aggregazione · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN e aggregazione · P50 | ms | 2,638 → 2,650 | 1.009× [0.994, 1.017] | 2,872 → 2,857 | 0.991× [0.987, 0.995] | 1,835 |
| JOIN e aggregazione · minimo dei campioni | ms | 2,586 → 2,599 | 0.996× [0.990, 1.016] | 2,824 → 2,768 | 0.967× [0.966, 0.982] | 1,821 |
| JOIN e aggregazione · massimo dei campioni | ms | 2,796 → 2,793 | 1.003× [0.947, 1.030] | 3,083 → 3,039 | 0.987× [0.935, 0.992] | 1,873 |
| Ordinamento non indicizzato · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Ordinamento non indicizzato · P50 | ms | 2,736 → 2,720 | 1.002× [0.970, 1.020] | 2,936 → 2,962 | 1.010× [0.973, 1.026] | 2,451 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 2,581 → 2,619 | 1.006× [1.001, 1.025] | 2,856 → 2,860 | 0.999× [0.993, 1.019] | 2,419 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 2,796 → 2,782 | 0.995× [0.990, 1.004] | 3,098 → 3,111 | 1.000× [0.992, 1.027] | 2,539 |
| JOIN di tre tabelle · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| JOIN di tre tabelle · P50 | µs | 51,750 → 50,020 | 0.967× [0.829, 1.016] | 73 → 70,646 | 0.953× [0.936, 0.973] | 20,938 |
| JOIN di tre tabelle · minimo dei campioni | µs | 42,709 → 41,916 | 1.007× [0.959, 1.047] | 63,709 → 64,125 | 1.010× [0.945, 1.038] | 16,833 |
| JOIN di tre tabelle · massimo dei campioni | µs | 110,375 → 109,792 | 0.992× [0.957, 1.001] | 161,417 → 158,959 | 0.985× [0.942, 1.075] | 39,292 |
| Funzione finestra di rango · numero campioni | unità | 8 → 8 | 1.000× [1.000, 1.000] | 8 → 8 | 1.000× [1.000, 1.000] | 8 |
| Funzione finestra di rango · P50 | µs | 89,646 → 88,500 | 0.984× [0.970, 1.015] | 113,500 → 115,146 | 1.018× [0.996, 1.034] | 95,584 |
| Funzione finestra di rango · minimo dei campioni | µs | 83,791 → 84,583 | 1.004× [0.994, 1.009] | 111,459 → 110,833 | 0.994× [0.978, 1.036] | 92,375 |
| Funzione finestra di rango · massimo dei campioni | µs | 102,500 → 103,875 | 1.014× [0.912, 1.066] | 130,291 → 133,708 | 1.035× [0.971, 1.076] | 125,292 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 1,234 → 1,250 | 1.013× [1.013, 1.013] | 2,422 → 2,438 | 1.006× [1.006, 1.006] | 0,129 |
| File principale | MiB | 1,234 → 1,250 | 1.013× [1.013, 1.013] | 2,422 → 2,438 | 1.006× [1.006, 1.006] | 0,129 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,620 → 1,600 | 0.988× [0.988, 0.988] | 0,826 → 0,821 | 0.994× [0.994, 0.994] | 0 |
| Potenza media attribuita | W | 1,4074 → 1,4036 | 0.996× [0.991, 1.000] | 1,3534 → 1,3588 | 1.006× [0.997, 1.008] | 1,1488 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 16 → 16 | 1.000× [0.727, 1.000] | 16 → 24 | 1.500× [1.250, 1.625] | 0 |
| CPU di sistema | ms | 11,109 → 11,056 | 1.013× [0.981, 1.019] | 12,202 → 11,911 | 0.985× [0.956, 1.000] | 0,335 |
| CPU totale | ms | 56,395 → 56,659 | 1.007× [0.993, 1.013] | 62,767 → 62,952 | 1.004× [0.992, 1.011] | 49,117 |
| CPU utente | ms | 45,415 → 45,406 | 1.006× [0.997, 1.011] | 50,539 → 51,041 | 1.014× [0.994, 1.015] | 48,782 |
| Occupazione CPU del processo | % | 98,79 → 98,79 | 1.000× [1.000, 1.000] | 98,93 → 98,94 | 1.000× [0.999, 1.000] | 100,02 |
| RSS corrente a fine telemetria | MiB | 11,812 → 11,750 | 0.995× [0.993, 0.996] | 12,047 → 12,219 | 1.013× [1.009, 1.014] | 9,406 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 2 → 2 | 1.000× [1.000, 1.000] | 2 → 2 | 1.000× [1.000, 1.000] | 0 |
| Velocità di scrittura attribuita | MiB/s | 35,106 → 34,871 | 0.993× [0.987, 1.006] | 31,522 → 31,474 | 0.996× [0.989, 1.008] | 0 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 80,667 → 80,412 | 1.003× [0.993, 1.004] | 85,872 → 86,344 | 1.008× [1.000, 1.010] | 56,366 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 132 → 132 | 1.000× [1.000, 1.023] | 128 → 137 | 1.071× [1.054, 1.078] | 165 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 11,812 → 11,750 | 0.995× [0.993, 0.996] | 12,047 → 12,219 | 1.013× [1.009, 1.014] | 9,406 |
| Intervallo wall della telemetria | ms | 56,971 → 57,354 | 1.007× [0.994, 1.013] | 63,448 → 63,544 | 1.004× [0.992, 1.011] | 49,109 |

### Interrogazioni analitiche — 100.000 righe, 3 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 71,916 → 74,067 | 1.016× [0.959, 1.058] | 0 |
| Scansione completa · frequenza di servizio | op/s | 102,62 → 95,23 | 0.923× [0.908, 0.969] | 79,61 → 77,12 | 0.969× [0.931, 0.999] | 89,68 |
| JOIN e aggregazione · frequenza di servizio | op/s | 49,45 → 48,82 | 0.981× [0.977, 0.996] | 43,92 → 44,12 | 1.005× [0.965, 1.046] | 42,17 |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 44,45 → 43,36 | 0.970× [0.970, 0.991] | 40,17 → 39,59 | 0.989× [0.963, 0.989] | 29,72 |
| Commit in preparazione | ms | 46,924 → 62,154 | 1.344× [1.222, 1.386] | 49,870 → 60,542 | 1.214× [1.126, 1.243] | 12,893 |
| Caricamento in preparazione | ms | 21,890 → 22,116 | 1.010× [1.007, 1.010] | 21,478 → 21,835 | 1.018× [1.013, 1.025] | 48,146 |
| Preparazione | ms | 109,086 → 103,110 | 0.945× [0.920, 0.969] | 184,753 → 179,731 | 0.973× [0.970, 0.976] | 79,106 |
| Apertura e schema in preparazione | ms | 40,477 → 18,803 | 0.465× [0.460, 0.492] | 40,425 → 23,277 | 0.576× [0.491, 0.751] | 17,755 |
| JOIN di tre tabelle · frequenza di servizio | op/s | 9.976,46 → 8.592,91 | 0.862× [0.861, 0.908] | 6.941,09 → 7.525,10 | 1.105× [0.872, 1.176] | 21.924,54 |
| Funzione finestra di rango · frequenza di servizio | op/s | 9.906,42 → 9.873,85 | 0.997× [0.974, 0.997] | 7.795,57 → 7.593,34 | 0.973× [0.960, 1.022] | 7.769,50 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scansione completa · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Scansione completa · P50 | ms | 9,556 → 10,820 | 1.129× [1.023, 1.155] | 12,079 → 12,782 | 1.044× [1.041, 1.127] | 10,590 |
| Scansione completa · minimo dei campioni | ms | 9,356 → 9,654 | 1.042× [1.032, 1.044] | 11,958 → 12,194 | 1.041× [1.005, 1.042] | 10,496 |
| Scansione completa · massimo dei campioni | ms | 10,331 → 11,067 | 1.076× [1.040, 1.107] | 13,535 → 13,700 | 1.047× [0.929, 1.057] | 12,359 |
| JOIN e aggregazione · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN e aggregazione · P50 | ms | 20,301 → 20,485 | 1.012× [1.002, 1.021] | 22,822 → 22,798 | 1.008× [0.949, 1.049] | 23,566 |
| JOIN e aggregazione · minimo dei campioni | ms | 19,752 → 20,368 | 1.028× [1.017, 1.040] | 22,661 → 21,971 | 0.970× [0.953, 1.046] | 23,537 |
| JOIN e aggregazione · massimo dei campioni | ms | 20,618 → 20,599 | 1.005× [0.994, 1.021] | 22,828 → 22,867 | 1.009× [0.966, 1.015] | 23,959 |
| Ordinamento non indicizzato · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Ordinamento non indicizzato · P50 | ms | 22,479 → 23,225 | 1.033× [1.003, 1.040] | 24,886 → 25,493 | 1.025× [1.011, 1.053] | 33,752 |
| Ordinamento non indicizzato · minimo dei campioni | ms | 22,110 → 22,325 | 1.010× [1.005, 1.011] | 24,705 → 24,510 | 0.998× [0.992, 1.007] | 33,294 |
| Ordinamento non indicizzato · massimo dei campioni | ms | 22,727 → 23,592 | 1.049× [1.014, 1.050] | 25,090 → 25,835 | 1.030× [1.010, 1.055] | 33,880 |
| JOIN di tre tabelle · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| JOIN di tre tabelle · P50 | µs | 79,958 → 115,416 | 1.210× [1.182, 1.638] | 110,708 → 113,750 | 0.971× [0.919, 1.214] | 46,458 |
| JOIN di tre tabelle · minimo dei campioni | µs | 74,333 → 73,375 | 0.987× [0.957, 1.080] | 99,417 → 106,875 | 1.059× [0.907, 1.224] | 35,250 |
| JOIN di tre tabelle · massimo dei campioni | µs | 140,083 → 145,917 | 1.131× [0.989, 1.175] | 213,542 → 175,583 | 0.793× [0.791, 1.076] | 55,583 |
| Funzione finestra di rango · numero campioni | unità | 3 → 3 | 1.000× [1.000, 1.000] | 3 → 3 | 1.000× [1.000, 1.000] | 3 |
| Funzione finestra di rango · P50 | µs | 97,250 → 101,083 | 1.045× [1.039, 1.055] | 127,500 → 128,083 | 0.994× [0.987, 1.058] | 130,750 |
| Funzione finestra di rango · minimo dei campioni | µs | 93,917 → 93,542 | 1.002× [0.935, 1.024] | 122,125 → 125,250 | 1.001× [0.986, 1.053] | 113,167 |
| Funzione finestra di rango · massimo dei campioni | µs | 109,458 → 109,208 | 1.017× [0.955, 1.032] | 135,750 → 137,958 | 1.016× [0.965, 1.084] | 140,625 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 8,047 → 8,062 | 1.002× [1.002, 1.002] | 16,766 → 16,781 | 1.001× [1.001, 1.001] | 1,199 |
| File principale | MiB | 8,047 → 8,062 | 1.002× [1.002, 1.002] | 16,766 → 16,781 | 1.001× [1.001, 1.001] | 1,199 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 1,123 → 1,121 | 0.998× [0.998, 0.998] | 0,539 → 0,538 | 0.999× [0.999, 0.999] | 3,987 |
| Potenza media attribuita | W | 1,4235 → 1,3912 | 0.970× [0.968, 0.993] | 1,3444 → 1,3531 | 1.006× [0.962, 1.017] | 1,3869 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 12 → 12 | 1.000× [0.923, 1.000] | 12 → 13 | 1.083× [1.000, 1.154] | 7 |
| CPU di sistema | ms | 24,373 → 29,061 | 1.240× [1.019, 1.268] | 31,138 → 31,833 | 1.015× [0.949, 1.255] | 12,154 |
| CPU totale | ms | 182,537 → 190,074 | 1.054× [1.014, 1.056] | 207,628 → 209,865 | 1.008× [0.998, 1.055] | 232,644 |
| CPU utente | ms | 158,164 → 161,013 | 1.023× [1.013, 1.027] | 176,490 → 178,032 | 1.007× [1.006, 1.025] | 220,639 |
| Occupazione CPU del processo | % | 98,98 → 99,04 | 1.000× [1.000, 1.001] | 99,03 → 99,07 | 1.000× [0.999, 1.001] | 99,43 |
| RSS corrente a fine telemetria | MiB | 28,922 → 36,453 | 1.258× [1.002, 1.261] | 29,172 → 36,766 | 1.262× [1.260, 1.265] | 26,578 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 9,035 → 9,035 | 1.000× [1.000, 1.000] | 4,781 |
| Velocità di scrittura attribuita | MiB/s | 48,963 → 47,055 | 0.949× [0.948, 0.987] | 43,082 → 42,653 | 0.993× [0.947, 1.004] | 20,435 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 262,672 → 267,606 | 1.020× [1.007, 1.023] | 281,889 → 286,298 | 1.014× [1.014, 1.016] | 324,502 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 984 → 1.723 | 1.750× [1.007, 1.751] | 971 → 1.715 | 1.764× [1.761, 1.766] | 1.176 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 28,922 → 37,438 | 1.293× [1.001, 1.295] | 29,172 → 37,688 | 1.294× [1.292, 1.298] | 26,578 |
| Intervallo wall della telemetria | ms | 184,531 → 192,013 | 1.053× [1.014, 1.055] | 209,722 → 211,828 | 1.007× [0.997, 1.056] | 233,974 |

### Valori TEXT e accessi per chiave — 1.000 righe, 100 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,886 → 10,985 | 1.011× [0.857, 1.011] | 0 |
| Commit in preparazione | ms | 12,386 → 16,864 | 1.362× [1.239, 1.396] | 13,344 → 15,916 | 1.198× [1.130, 1.260] | 9,590 |
| Caricamento in preparazione | ms | 2,356 → 2,320 | 1.102× [0.894, 1.129] | 1,867 → 2,066 | 1.098× [0.968, 1.161] | 1,282 |
| Preparazione | ms | 35,893 → 31,773 | 0.891× [0.871, 0.980] | 47,492 → 42,427 | 0.883× [0.867, 0.894] | 19,694 |
| Apertura e schema in preparazione | ms | 21,368 → 12,844 | 0.643× [0.591, 0.705] | 20,442 → 12,478 | 0.610× [0.590, 0.635] | 9,207 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 9.139,31 → 9.295,01 | 1.004× [0.973, 1.029] | 9.359,53 → 9.677,27 | 1.040× [0.980, 1.044] | 17.009,09 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 5.207,87 → 5.275,00 | 1.004× [0.957, 1.023] | 5.396,46 → 5.425,94 | 1.000× [0.965, 1.032] | 8.723,43 |
| Chiave TEXT presente · frequenza di servizio | op/s | 54.544,10 → 54.372,38 | 0.977× [0.944, 0.997] | 55.042,07 → 57.569,07 | 1.046× [1.022, 1.400] | 165.175,41 |
| Chiave TEXT assente · frequenza di servizio | op/s | 278.198,17 → 261.978,30 | 0.866× [0.811, 0.995] | 287.389,36 → 310.965,58 | 1.111× [0.910, 1.157] | 226.265,33 |
| Intervallo TEXT · frequenza di servizio | op/s | 22.299,64 → 22.445,03 | 0.999× [0.968, 1.030] | 22.874,57 → 23.455,80 | 1.034× [0.966, 1.041] | 61.860,36 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 118,39 → 113,09 | 1.107× [0.904, 1.287] | 128,15 → 110,21 | 0.903× [0.845, 0.973] | 107,13 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 431,01 → 439,19 | 1.041× [0.903, 1.074] | 422,23 → 438,82 | 1.031× [0.933, 1.039] | 64.284,54 |
| UPDATE TEXT · frequenza di servizio | op/s | 92,92 → 90,32 | 1.055× [0.931, 1.243] | 98,31 → 88,76 | 0.931× [0.881, 0.965] | 106,93 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 104,208 → 102,979 | 0.988× [0.968, 1.015] | 103,666 → 102,458 | 0.991× [0.981, 0.992] | 58,520 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 125,500 → 124,167 | 1.130× [0.989, 1.151] | 121,292 → 106,042 | 0.874× [0.859, 1.145] | 63,125 |
| Uguaglianza TEXT non indicizzata · P99 | µs | 146,708 → 148,959 | 1.047× [0.970, 1.104] | 129,708 → 113,667 | 0.876× [0.752, 1.201] | 68,667 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 102,958 → 102,125 | 0.992× [0.970, 1.021] | 102,750 → 101,708 | 0.991× [0.981, 0.994] | 54,208 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 154,375 → 157,583 | 1.211× [0.949, 1.253] | 138,333 → 128,084 | 0.862× [0.793, 1.111] | 72,667 |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| LIKE TEXT non indicizzato · P50 | µs | 181,875 → 181,333 | 0.997× [0.974, 1.031] | 177,729 → 178,458 | 1.012× [0.985, 1.035] | 112 |
| LIKE TEXT non indicizzato · P95 | µs | 224,959 → 225,417 | 1.005× [1.001, 1.192] | 215,917 → 192,041 | 0.889× [0.855, 1.152] | 122,458 |
| LIKE TEXT non indicizzato · P99 | µs | 276,542 → 263,625 | 0.975× [0.953, 1.167] | 225,459 → 200,708 | 0.870× [0.728, 1.125] | 133,583 |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 179,166 → 179,292 | 1.001× [0.976, 1.027] | 175,459 → 176,916 | 1.014× [0.985, 1.038] | 108,417 |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 314,125 → 306,167 | 0.986× [0.894, 1.237] | 257,625 → 235,458 | 0.864× [0.789, 1.171] | 170,709 |
| Chiave TEXT presente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT presente · P50 | µs | 15,917 → 16,125 | 1.013× [1.000, 1.021] | 15,875 → 15,958 | 0.997× [0.666, 1.005] | 5,666 |
| Chiave TEXT presente · P95 | µs | 22,792 → 22,333 | 0.987× [0.975, 1.175] | 21,917 → 16,542 | 0.783× [0.755, 0.843] | 6,375 |
| Chiave TEXT presente · P99 | µs | 28,541 → 28,333 | 0.993× [0.831, 1.063] | 29,209 → 27,958 | 1.020× [0.745, 1.047] | 10,583 |
| Chiave TEXT presente · minimo dei campioni | µs | 15,584 → 15,833 | 1.019× [0.995, 1.021] | 15,584 → 15,625 | 1.003× [0.902, 1.003] | 5,291 |
| Chiave TEXT presente · massimo dei campioni | µs | 159,875 → 166,084 | 1.287× [1.000, 1.340] | 140,625 → 136,166 | 0.886× [0.877, 1.208] | 29,416 |
| Chiave TEXT assente · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Chiave TEXT assente · P50 | µs | 1,375 → 1,458 | 1.060× [1.000, 1.124] | 1,334 → 1,416 | 1.045× [1.031, 1.062] | 4,167 |
| Chiave TEXT assente · P95 | µs | 1,792 → 2 | 1.116× [1.036, 1.222] | 1,666 → 1,584 | 0.951× [0.864, 1.195] | 5,125 |
| Chiave TEXT assente · P99 | µs | 2,917 → 5,958 | 1.339× [1.036, 2.485] | 2,541 → 2,542 | 1.000× [0.429, 1.269] | 6,541 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,291 → 1,333 | 1.033× [1.033, 1.065] | 1,291 → 1,292 | 1.033× [1.000, 1.034] | 4,041 |
| Chiave TEXT assente · massimo dei campioni | µs | 206,750 → 229,042 | 1.215× [0.976, 1.318] | 210,875 → 181,500 | 0.803× [0.799, 1.127] | 10,458 |
| Intervallo TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| Intervallo TEXT · P50 | µs | 40,042 → 40,375 | 1.008× [0.972, 1.023] | 39,770 → 39,688 | 1.001× [0.986, 1.002] | 15,834 |
| Intervallo TEXT · P95 | µs | 61,083 → 59,375 | 0.977× [0.965, 1.059] | 53,500 → 50 | 0.933× [0.852, 1.161] | 18,500 |
| Intervallo TEXT · P99 | µs | 68,875 → 66,041 | 1.003× [0.959, 1.091] | 59,875 → 50,958 | 0.850× [0.797, 1.061] | 26,875 |
| Intervallo TEXT · minimo dei campioni | µs | 38,750 → 39 | 1.006× [0.980, 1.019] | 38,625 → 38,542 | 0.999× [0.990, 1.005] | 14,958 |
| Intervallo TEXT · massimo dei campioni | µs | 88,458 → 77,167 | 0.872× [0.867, 1.193] | 76,625 → 64,125 | 0.837× [0.686, 1.666] | 28,708 |
| UPDATE TEXT · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT · P50 | ms | 10,732 → 10,455 | 0.899× [0.784, 1.029] | 9,900 → 11,986 | 1.095× [1.007, 1.302] | 10,970 |
| UPDATE TEXT · P95 | ms | 14,540 → 14,923 | 0.970× [0.939, 1.077] | 14,840 → 14,914 | 1.003× [1.002, 1.016] | 11,924 |
| UPDATE TEXT · P99 | ms | 16,398 → 15,962 | 0.949× [0.913, 1.085] | 16,529 → 15,974 | 1.008× [0.966, 1.059] | 12,026 |
| UPDATE TEXT · minimo dei campioni | ms | 6,393 → 6,402 | 1.001× [0.558, 1.054] | 6,230 → 6,249 | 1.077× [0.987, 1.177] | 3,481 |
| UPDATE TEXT · massimo dei campioni | ms | 17,496 → 16,806 | 1.052× [0.855, 1.123] | 18,461 → 17,850 | 0.961× [0.909, 0.969] | 12,335 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 8,356 → 7,963 | 0.834× [0.717, 1.039] | 7,419 → 9,713 | 1.132× [1.024, 1.339] | 10,948 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 12,241 → 12,872 | 1.017× [1.011, 1.068] | 11,936 → 12,830 | 1.075× [1.001, 1.096] | 11,906 |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 12,949 → 13,029 | 1.048× [1.006, 1.062] | 13,380 → 13,687 | 1.035× [0.976, 1.106] | 12,008 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 4,262 → 4,386 | 1.033× [0.468, 1.063] | 4,051 → 4,249 | 1.056× [1.049, 1.072] | 3,469 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 12,996 → 14,770 | 1.069× [1.055, 1.137] | 14,575 → 15,120 | 0.972× [0.918, 1.146] | 12,321 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 → 100 | 1.000× [1.000, 1.000] | 100 → 100 | 1.000× [1.000, 1.000] | 100 |
| UPDATE TEXT, esecuzione · P50 | ms | 2,269 → 2,287 | 0.998× [0.961, 1.152] | 2,343 → 2,404 | 1.026× [0.984, 1.079] | 0,017 |
| UPDATE TEXT, esecuzione · P95 | ms | 3,567 → 3,069 | 0.801× [0.784, 1.043] | 3,129 → 2,841 | 0.908× [0.894, 1.022] | 0,023 |
| UPDATE TEXT, esecuzione · P99 | ms | 4,499 → 3,613 | 0.803× [0.706, 1.128] | 5,002 → 4,689 | 0.932× [0.912, 1.023] | 0,039 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,440 → 1,451 | 1.017× [1.007, 1.026] | 1,463 → 1,467 | 1.000× [0.985, 1.071] | 0,005 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,160 → 4,556 | 0.907× [0.695, 0.989] | 5,241 → 4,863 | 1.001× [0.894, 1.009] | 0,046 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 10,562 → 11,766 | 1.098× [1.083, 1.201] | 10,859 → 11,750 | 1.141× [1.076, 1.167] | 0,207 |
| File principale | MiB | 9,844 → 11,406 | 1.159× [1.159, 1.159] | 10,141 → 11,719 | 1.156× [1.156, 1.156] | 0,207 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,056 → 2,740 | 0.897× [0.897, 0.897] | 3,012 → 2,706 | 0.898× [0.898, 0.898] | 14,057 |
| Potenza media attribuita | W | 0,1698 → 0,1776 | 1.046× [0.880, 1.299] | 0,1677 → 0,1773 | 0.970× [0.881, 1.057] | 0,0435 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.433 → 1.549 | 1.081× [1.073, 1.095] | 1.433 → 1.545 | 1.079× [1.072, 1.080] | 1.226 |
| CPU di sistema | ms | 169,550 → 165,812 | 0.978× [0.941, 1.146] | 176,335 → 167,854 | 0.977× [0.952, 1.099] | 44,766 |
| CPU totale | ms | 354,026 → 348,435 | 0.984× [0.949, 1.102] | 361,929 → 351,952 | 0.977× [0.972, 1.070] | 76,769 |
| CPU utente | ms | 187,618 → 187,350 | 0.990× [0.956, 1.064] | 185,594 → 184,098 | 0.992× [0.976, 1.044] | 31,736 |
| Occupazione CPU del processo | % | 31,33 → 29,88 | 1.161× [0.918, 1.170] | 33,19 → 28,74 | 0.908× [0.866, 1.033] | 7,96 |
| RSS corrente a fine telemetria | MiB | 10,125 → 10,156 | 1.005× [0.997, 1.012] | 10,234 → 10,234 | 1.000× [1.000, 1.003] | 7,828 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 30,078 → 31,250 | 1.039× [1.039, 1.039] | 30,547 → 31,707 | 1.038× [1.038, 1.038] | 2,910 |
| Velocità di scrittura attribuita | MiB/s | 26,621 → 26,957 | 1.094× [0.969, 1.281] | 28,608 → 26,939 | 0.969× [0.920, 1.002] | 3,016 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 193,939 → 205,854 | 1.054× [0.836, 1.122] | 197,862 → 202,891 | 1.094× [0.913, 1.133] | 41,970 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 99 → 96 | 0.932× [0.909, 1.231] | 98 → 96 | 0.939× [0.925, 1.032] | 40 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 10,125 → 10,156 | 1.005× [0.997, 1.012] | 10,234 → 10,234 | 1.000× [1.000, 1.003] | 7,828 |
| Intervallo wall della telemetria | s | 1,130 → 1,159 | 0.949× [0.811, 1.073] | 1,068 → 1,177 | 1.071× [1.036, 1.128] | 0,965 |

### Valori TEXT e accessi per chiave — 10.000 righe, 20 ripetizioni per operazione (3 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Consolidamento | ms | 0 → 0 | — | 11,260 → 11,491 | 1.050× [0.922, 1.132] | 0 |
| Commit in preparazione | ms | 24,485 → 32,596 | 1.393× [1.242, 1.564] | 27,623 → 37,763 | 1.386× [0.768, 1.479] | 16,544 |
| Caricamento in preparazione | ms | 13,351 → 12,081 | 0.905× [0.904, 0.928] | 12,076 → 12,500 | 1.026× [0.982, 1.086] | 11,525 |
| Preparazione | ms | 60,231 → 58,193 | 1.051× [0.939, 1.063] | 78,597 → 75,178 | 0.956× [0.822, 1.088] | 36,447 |
| Apertura e schema in preparazione | ms | 21,533 → 13,307 | 0.608× [0.583, 0.727] | 22,062 → 13,327 | 0.653× [0.483, 0.700] | 8,823 |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 1.046,72 → 1.051,29 | 0.999× [0.986, 1.020] | 1.037,51 → 1.061,83 | 1.023× [0.989, 1.030] | 2.004,11 |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 580,29 → 579,91 | 0.994× [0.972, 1.015] | 576,92 → 564,80 | 0.987× [0.965, 1.014] | 1.016,07 |
| Chiave TEXT presente · frequenza di servizio | op/s | 32.631,01 → 32.786,99 | 0.989× [0.969, 1.053] | 33.458,80 → 33.461,15 | 1.023× [0.982, 1.049] | 111.810,55 |
| Chiave TEXT assente · frequenza di servizio | op/s | 15.154,37 → 15.172,60 | 1.014× [0.990, 1.048] | 14.800,17 → 14.636,39 | 0.986× [0.986, 1.112] | 197.447,01 |
| Intervallo TEXT · frequenza di servizio | op/s | 21.950,84 → 22.321,40 | 1.010× [0.997, 1.024] | 21.913,82 → 22.451,93 | 1.019× [1.012, 1.062] | 52.608,60 |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 82,46 → 75,82 | 0.903× [0.875, 1.059] | 77,24 → 72,98 | 0.934× [0.910, 0.945] | 89,49 |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 93,37 → 92,70 | 0.983× [0.977, 0.995] | 91,34 → 93,02 | 0.993× [0.993, 1.027] | 114.943,85 |
| UPDATE TEXT · frequenza di servizio | op/s | 43,79 → 41,71 | 0.936× [0.923, 1.030] | 41,79 → 40,60 | 0.959× [0.947, 0.981] | 89,40 |

#### Distribuzioni di latenza

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Uguaglianza TEXT non indicizzata · P50 | µs | 952,542 → 949,396 | 1.002× [0.981, 1.004] | 951,167 → 941,458 | 0.983× [0.981, 1.001] | 502,396 |
| Uguaglianza TEXT non indicizzata · P95 | µs | 964,208 → 963,458 | 1.008× [0.979, 1.023] | 968,875 → 946,334 | 0.977× [0.929, 1.040] | 516,208 |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 946,541 → 943 | 1.001× [0.984, 1.006] | 946,834 → 937,250 | 0.983× [0.983, 1.005] | 447,416 |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 0,988 → 0,971 | 0.977× [0.962, 1.169] | 1,022 → 0,996 | 0.940× [0.853, 1.139] | 0,590 |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| LIKE TEXT non indicizzato · P50 | ms | 1,714 → 1,715 | 1.006× [0.986, 1.011] | 1,715 → 1,764 | 1.014× [0.990, 1.032] | 0,978 |
| LIKE TEXT non indicizzato · P95 | ms | 1,745 → 1,765 | 1.011× [1.002, 1.194] | 1,776 → 1,810 | 1.019× [0.948, 1.072] | 1,000 |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 1,696 → 1,702 | 1.005× [0.982, 1.013] | 1,706 → 1,746 | 1.012× [0.988, 1.034] | 0,959 |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 1,876 → 1,861 | 0.992× [0.977, 1.120] | 1,858 → 1,865 | 0.997× [0.957, 1.051] | 1,099 |
| Chiave TEXT presente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT presente · P50 | µs | 24,750 → 25,479 | 1.025× [1.023, 1.040] | 25,334 → 24,396 | 0.997× [0.947, 1.025] | 7,374 |
| Chiave TEXT presente · P95 | µs | 32,667 → 30,958 | 0.954× [0.912, 0.989] | 31,334 → 31,958 | 0.987× [0.757, 1.020] | 10,792 |
| Chiave TEXT presente · minimo dei campioni | µs | 16,167 → 16,500 | 1.026× [1.005, 1.064] | 16,541 → 16,583 | 0.992× [0.845, 1.010] | 6,834 |
| Chiave TEXT presente · massimo dei campioni | µs | 139,917 → 138,917 | 0.993× [0.762, 1.081] | 126,958 → 132,166 | 1.026× [1.023, 1.041] | 29,292 |
| Chiave TEXT assente · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Chiave TEXT assente · P50 | µs | 1,667 → 1,667 | 1.050× [0.976, 1.054] | 1,666 → 1,708 | 1.025× [1.025, 1.079] | 4,667 |
| Chiave TEXT assente · P95 | µs | 7,417 → 7,917 | 1.006× [0.985, 1.067] | 7,167 → 7,292 | 1.017× [1.000, 1.036] | 6,041 |
| Chiave TEXT assente · minimo dei campioni | µs | 1,500 → 1,541 | 1.028× [1.000, 1.056] | 1,459 → 1,542 | 1.057× [0.973, 1.115] | 4,500 |
| Chiave TEXT assente · massimo dei campioni | ms | 1,283 → 1,277 | 0.985× [0.951, 1.009] | 1,310 → 1,326 | 1.014× [0.892, 1.016] | 0,010 |
| Intervallo TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| Intervallo TEXT · P50 | µs | 43,438 → 43,125 | 0.993× [0.980, 0.998] | 41,896 → 41,792 | 0.997× [0.994, 1.003] | 18 |
| Intervallo TEXT · P95 | µs | 59,458 → 59 | 0.998× [0.972, 1.047] | 60,792 → 58,958 | 0.971× [0.757, 0.979] | 22,208 |
| Intervallo TEXT · minimo dei campioni | µs | 27,084 → 26,750 | 0.989× [0.973, 1.020] | 27,625 → 26,958 | 0.980× [0.974, 0.995] | 16,958 |
| Intervallo TEXT · massimo dei campioni | µs | 75,542 → 64,500 | 0.917× [0.840, 0.932] | 75,291 → 70,291 | 0.869× [0.784, 0.990] | 33,792 |
| UPDATE TEXT · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT · P50 | ms | 22,880 → 23,956 | 1.048× [1.026, 1.089] | 22,988 → 24,031 | 1.045× [1.023, 1.088] | 11,014 |
| UPDATE TEXT · P95 | ms | 23,930 → 24,948 | 1.086× [1.041, 1.124] | 24,826 → 25,760 | 1.006× [0.963, 1.076] | 11,953 |
| UPDATE TEXT · minimo dei campioni | ms | 21,009 → 21,772 | 1.002× [0.994, 1.042] | 20,964 → 22,104 | 1.054× [1.005, 1.151] | 10,821 |
| UPDATE TEXT · massimo dei campioni | ms | 23,936 → 25,468 | 1.084× [0.489, 1.191] | 35,713 → 35,606 | 0.997× [0.753, 1.019] | 11,991 |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 12,087 → 13,104 | 1.084× [1.036, 1.148] | 12,055 → 13,364 | 1.090× [1.067, 1.160] | 11,002 |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 13,180 → 14,198 | 1.144× [1.057, 1.206] | 13,781 → 14,330 | 1.028× [0.948, 1.102] | 11,944 |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 10,227 → 10,845 | 1.033× [0.974, 1.084] | 10,339 → 11,407 | 1.103× [1.034, 1.363] | 10,799 |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 13,213 → 14,864 | 1.147× [0.357, 1.327] | 24,569 → 24,682 | 0.986× [0.679, 1.042] | 11,983 |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 → 20 | 1.000× [1.000, 1.000] | 20 → 20 | 1.000× [1.000, 1.000] | 20 |
| UPDATE TEXT, esecuzione · P50 | ms | 10,715 → 10,802 | 1.018× [1.003, 1.024] | 10,946 → 10,746 | 0.997× [0.978, 1.005] | 0,007 |
| UPDATE TEXT, esecuzione · P95 | ms | 10,839 → 11,092 | 1.012× [1.012, 1.023] | 11,040 → 11,061 | 1.014× [0.977, 1.038] | 0,016 |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,403 → 10,534 | 1.010× [1.005, 1.035] | 10,697 → 10,369 | 0.974× [0.963, 1.004] | 0,006 |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 11,086 → 11,115 | 1.020× [1.003, 1.024] | 11,144 → 11,201 | 1.023× [0.975, 1.032] | 0,018 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 4,500 → 4,812 | 1.069× [1.069, 1.069] | 6,953 → 7,266 | 1.045× [1.045, 1.045] | 1,926 |
| File principale | MiB | 4,500 → 4,812 | 1.069× [1.069, 1.069] | 6,953 → 7,266 | 1.045× [1.045, 1.045] | 1,926 |
| WAL finale | B | 0 → 0 | — | 0 → 0 | — | 0 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 8,571 → 8,062 | 0.941× [0.941, 0.941] | 6,253 → 6,014 | 0.962× [0.962, 0.962] | 0,284 |
| Potenza media attribuita | W | 0,7162 → 0,6923 | 0.961× [0.940, 1.033] | 0,7141 → 0,7015 | 0.974× [0.957, 0.985] | 0,2097 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 345 → 377 | 1.093× [1.093, 1.178] | 350 → 380 | 1.086× [1.062, 1.111] | 242 |
| CPU di sistema | ms | 62,948 → 64,663 | 1.039× [1.009, 1.062] | 66,948 → 64,537 | 0.957× [0.951, 1.003] | 6,115 |
| CPU totale | ms | 298,019 → 299,423 | 1.012× [1.003, 1.020] | 312,854 → 308,587 | 1.005× [0.979, 1.019] | 52,976 |
| CPU utente | ms | 235,013 → 235,932 | 1.001× [0.999, 1.015] | 245,395 → 244,694 | 1.006× [0.987, 1.036] | 46,752 |
| Occupazione CPU del processo | % | 56,41 → 54,33 | 0.961× [0.945, 1.030] | 57,14 → 55,03 | 0.966× [0.963, 0.971] | 19,56 |
| RSS corrente a fine telemetria | MiB | 18,406 → 18,469 | 1.003× [1.003, 1.014] | 18,531 → 18,516 | 1.003× [0.996, 1.011] | 12,969 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 38,570 → 38,797 | 1.006× [1.006, 1.006] | 43,480 → 43,695 | 1.005× [1.005, 1.005] | 0,547 |
| Velocità di scrittura attribuita | MiB/s | 73,010 → 70,428 | 0.948× [0.939, 1.033] | 78,877 → 76,970 | 0.971× [0.952, 0.989] | 2,018 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita | mJ | 378,885 → 382,054 | 1.007× [1.005, 1.020] | 393,642 → 394,119 | 1.008× [1.001, 1.010] | 56,809 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 236 → 235 | 0.996× [0.983, 1.082] | 238 → 236 | 1.017× [0.959, 1.049] | 227 |
| Page-in | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Picco RSS del processo a fine telemetria | MiB | 18,406 → 18,469 | 1.003× [1.003, 1.014] | 18,531 → 18,516 | 1.003× [0.996, 1.011] | 12,969 |
| Intervallo wall della telemetria | ms | 528,286 → 550,870 | 1.062× [0.974, 1.071] | 551,245 → 567,691 | 1.035× [1.016, 1.055] | 270,969 |

### Dataset partizionati di grandi dimensioni — 32 MiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | ms | 85,385 → 101,889 | 1.193× [1.193, 1.193] | 100,512 → 103,270 | 1.027× [1.027, 1.027] | 75,350 |
| Consolidamento | ms | 0 → 0 | — | 13,199 → 11,443 | 0.867× [0.867, 0.867] | 0 |
| Caricamento SQL | ms | 27,252 → 26,887 | 0.987× [0.987, 0.987] | 28,286 → 28,352 | 1.002× [1.002, 1.002] | 104,051 |
| Durata totale del caricamento | ms | 133,942 → 141,719 | 1.058× [1.058, 1.058] | 163,578 → 157,324 | 0.962× [0.962, 0.962] | 189,714 |
| Lettura del payload logico | GiB/s | 2,913 → 2,436 | 0.836× [0.836, 0.836] | 2,443 → 2,481 | 1.016× [1.016, 1.016] | 2,915 |
| Lettura logica con aperture e verifica | GiB/s | 2,389 → 1,971 | 0.825× [0.825, 0.825] | 1,953 → 1,983 | 1.016× [1.016, 1.016] | 2,313 |
| Scansione e materializzazione | ms | 10,728 → 12,829 | 1.196× [1.196, 1.196] | 12,792 → 12,596 | 0.985× [0.985, 0.985] | 10,719 |
| Aperture durante scansione | µs | 266,084 → 306,250 | 1.151× [1.151, 1.151] | 293,250 → 278,875 | 0.951× [0.951, 0.951] | 503,625 |
| Durata totale della scansione | ms | 13,082 → 15,852 | 1.212× [1.212, 1.212] | 16,004 → 15,756 | 0.985× [0.985, 0.985] | 13,510 |
| Preparazione | ms | 21,244 → 12,863 | 0.605× [0.605, 0.605] | 21,511 → 14,190 | 0.660× [0.660, 0.660] | 9,933 |
| Verifica dei risultati | ms | 2,036 → 2,639 | 1.296× [1.296, 1.296] | 2,837 → 2,804 | 0.988× [0.988, 0.988] | 1,987 |
| Durata totale del carico | ms | 147,025 → 157,571 | 1.072× [1.072, 1.072] | 179,582 → 173,080 | 0.964× [0.964, 0.964] | 203,225 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | MiB | 32 → 32 | 1.000× [1.000, 1.000] | 32 → 32 | 1.000× [1.000, 1.000] | 32 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,266 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |
| File principale | MiB | 36,219 → 36,219 | 1.000× [1.000, 1.000] | 36,266 → 36,281 | 1.000× [1.000, 1.000] | 32,133 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,875 → 3,873 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5873 → 0,5656 | 0.963× [0.963, 0.963] | 0,5017 → 0,5221 | 1.041× [1.041, 1.041] | 1,1465 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 48 → 50 | 1.042× [1.042, 1.042] | 65 → 64 | 0.985× [0.985, 0.985] | 34 |
| CPU totale per riga logica del carico | ns/riga | 351.265,62 → 448.742,19 | 1.278× [1.278, 1.278] | 461.121,09 → 462.011,72 | 1.002× [1.002, 1.002] | 701.195,31 |
| CPU di sistema | ms | 49,113 → 72,404 | 1.474× [1.474, 1.474] | 75,215 → 75,594 | 1.005× [1.005, 1.005] | 156,689 |
| CPU totale | ms | 89,924 → 114,878 | 1.278× [1.278, 1.278] | 118,047 → 118,275 | 1.002× [1.002, 1.002] | 179,506 |
| CPU utente | ms | 40,811 → 42,474 | 1.041× [1.041, 1.041] | 42,832 → 42,681 | 0.996× [0.996, 0.996] | 22,817 |
| Occupazione CPU del processo | % | 61,16 → 72,91 | 1.192× [1.192, 1.192] | 65,73 → 68,34 | 1.040× [1.040, 1.040] | 88,33 |
| RSS corrente a fine telemetria | MiB | 55,719 → 55,703 | 1.000× [1.000, 1.000] | 55,734 → 55,734 | 1.000× [1.000, 1.000] | 45,312 |
| Byte letti attribuiti dal sistema | B | 0 → 0 | — | 0 → 0 | — | 0 |
| Velocità di lettura attribuita | B/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Byte scritti attribuiti dal sistema | MiB | 140,430 → 140,430 | 1.000× [1.000, 1.000] | 140,512 → 140,523 | 1.000× [1.000, 1.000] | 65,133 |
| Velocità di scrittura attribuita | MiB/s | 955,145 → 891,215 | 0.933× [0.933, 0.933] | 782,437 → 811,898 | 1.038× [1.038, 1.038] | 320,497 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,763 → 2,852 | 1.032× [1.032, 1.032] | 2,883 → 2,892 | 1.003× [1.003, 1.003] | 7,456 |
| Energia attribuita | mJ | 86,353 → 89,130 | 1.032× [1.032, 1.032] | 90,099 → 90,367 | 1.003× [1.003, 1.003] | 233,000 |
| Energia attribuita per riga logica del carico | nJ/riga | 337.315,41 → 348.162,79 | 1.032× [1.032, 1.032] | 351.950,11 → 352.996,18 | 1.003× [1.003, 1.003] | 910.154,84 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.221 → 3.219 | 0.999× [0.999, 0.999] | 3.222 → 3.222 | 1.000× [1.000, 1.000] | 2.565 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 4 |
| Picco RSS del processo a fine telemetria | MiB | 55,719 → 55,703 | 1.000× [1.000, 1.000] | 55,734 → 55,734 | 1.000× [1.000, 1.000] | 45,328 |
| Intervallo wall della telemetria | ms | 147,025 → 157,571 | 1.072× [1.072, 1.072] | 179,582 → 173,080 | 0.964× [0.964, 0.964] | 203,225 |

### Dataset partizionati di grandi dimensioni — 1 GiB di payload logico (entro la RAM fisica) (1 coppie)

#### Durate e throughput

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Commit e checkpoint | s | 3,062 → 3,171 | 1.036× [1.036, 1.036] | 2,922 → 5,945 | 2.035× [2.035, 2.035] | 3,022 |
| Consolidamento | ms | 0 → 0 | — | 365,036 → 416,143 | 1.140× [1.140, 1.140] | 0 |
| Caricamento SQL | s | 0,882 → 0,896 | 1.016× [1.016, 1.016] | 0,887 → 0,894 | 1.007× [1.007, 1.007] | 3,285 |
| Durata totale del caricamento | s | 4,600 → 4,478 | 0.973× [0.973, 0.973] | 4,835 → 7,701 | 1.593× [1.593, 1.593] | 6,638 |
| Lettura del payload logico | GiB/s | 3,383 → 3,331 | 0.985× [0.985, 0.985] | 3,395 → 3,429 | 1.010× [1.010, 1.010] | 3,320 |
| Lettura logica con aperture e verifica | GiB/s | 2,586 → 2,549 | 0.986× [0.986, 0.986] | 2,591 → 2,617 | 1.010× [1.010, 1.010] | 2,447 |
| Scansione e materializzazione | ms | 295,566 → 300,192 | 1.016× [1.016, 1.016] | 294,579 → 291,634 | 0.990× [0.990, 0.990] | 301,208 |
| Aperture durante scansione | ms | 8,878 → 8,669 | 0.977× [0.977, 0.977] | 8,802 → 8,664 | 0.984× [0.984, 0.984] | 16,064 |
| Durata totale della scansione | ms | 386,756 → 392,272 | 1.014× [1.014, 1.014] | 385,901 → 382,114 | 0.990× [0.990, 0.990] | 408,601 |
| Preparazione | ms | 653,859 → 407,841 | 0.624× [0.624, 0.624] | 659,052 → 443,741 | 0.673× [0.673, 0.673] | 315,391 |
| Verifica dei risultati | ms | 80,055 → 81,097 | 1.013× [1.013, 1.013] | 80,321 → 79,745 | 0.993× [0.993, 0.993] | 79,515 |
| Durata totale del carico | s | 4,987 → 4,870 | 0.977× [0.977, 0.977] | 5,221 → 8,083 | 1.548× [1.548, 1.548] | 7,047 |

#### Esiti e volumi

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Payload logico verificato | GiB | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |

#### Memoria e occupazione

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Spazio allocato dal filesystem | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |
| File principale | GiB | 1,132 → 1,132 | 1.000× [1.000, 1.000] | 1,133 → 1,134 | 1.000× [1.000, 1.000] | 1,004 |

#### Telemetria del processo

| Indicatore | Unità | Delta prima → dopo | Delta C/P [min, max] | Consolidato prima → dopo | Consolidato C/P [min, max] | Riferimento |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Scrittura attribuita per byte del file principale finale | × | 3,877 → 3,877 | 1.000× [1.000, 1.000] | 3,875 → 3,873 | 1.000× [1.000, 1.000] | 2,027 |
| Scrittura attribuita per byte di payload logico SQL | × | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Potenza media attribuita | W | 0,5455 → 0,5630 | 1.032× [1.032, 1.032] | 0,5241 → 0,3395 | 0.648× [0.648, 0.648] | 1,0237 |
| Operazioni di input contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Frequenza operazioni di blocco attribuite | op/s | 0 → 0 | — | 0 → 0 | — | 0 |
| Operazioni di output contate dal sistema | unità | 0 → 0 | — | 0 → 0 | — | 0 |
| Cambi di contesto | unità | 1.730 → 1.644 | 0.950× [0.950, 0.950] | 2.060 → 2.051 | 0.996× [0.996, 0.996] | 1.006 |
| CPU totale per riga logica del carico | ns/riga | 418.683,23 → 429.917,97 | 1.027× [1.027, 1.027] | 421.072,88 → 421.118,65 | 1.000× [1.000, 1.000] | 700.287,84 |
| CPU di sistema | s | 2,107 → 2,192 | 1.040× [1.040, 1.040] | 2,122 → 2,115 | 0.997× [0.997, 0.997] | 5,011 |
| CPU totale | s | 3,430 → 3,522 | 1.027× [1.027, 1.027] | 3,449 → 3,450 | 1.000× [1.000, 1.000] | 5,737 |
| CPU utente | s | 1,322 → 1,330 | 1.006× [1.006, 1.006] | 1,327 → 1,335 | 1.006× [1.006, 1.006] | 0,726 |
| Occupazione CPU del processo | % | 68,78 → 72,32 | 1.051× [1.051, 1.051] | 66,07 → 42,68 | 0.646× [0.646, 0.646] | 81,41 |
| RSS corrente a fine telemetria | MiB | 56,594 → 56,547 | 0.999× [0.999, 0.999] | 56,484 → 56,500 | 1.000× [1.000, 1.000] | 45,641 |
| Byte letti attribuiti dal sistema | KiB | 196 → 40 | 0.204× [0.204, 0.204] | 0 → 0 | — | 84 |
| Velocità di lettura attribuita | KiB/s | 39,304 → 8,214 | 0.209× [0.209, 0.209] | 0 → 0 | — | 11,920 |
| Byte scritti attribuiti dal sistema | GiB | 4,388 → 4,388 | 1.000× [1.000, 1.000] | 4,391 → 4,391 | 1.000× [1.000, 1.000] | 2,035 |
| Velocità di scrittura attribuita | MiB/s | 901,142 → 922,750 | 1.024× [1.024, 1.024] | 861,171 → 556,310 | 0.646× [0.646, 0.646] | 295,727 |
| Disponibilità del contatore energia | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Energia attribuita per GiB di payload logico | J/GiB | 2,720 → 2,742 | 1.008× [1.008, 1.008] | 2,736 → 2,744 | 1.003× [1.003, 1.003] | 7,213 |
| Energia attribuita | J | 2,720 → 2,742 | 1.008× [1.008, 1.008] | 2,736 → 2,744 | 1.003× [1.003, 1.003] | 7,213 |
| Energia attribuita per riga logica del carico | nJ/riga | 332.072,27 → 334.713,56 | 1.008× [1.008, 1.008] | 334.041,43 → 334.946,93 | 1.003× [1.003, 1.003] | 880.545,52 |
| Disponibilità del contatore page fault | 0/1 | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 1 |
| Page fault | unità | 3.277 → 3.274 | 0.999× [0.999, 0.999] | 3.269 → 3.271 | 1.001× [1.001, 1.001] | 2.867 |
| Page-in | unità | 1 → 1 | 1.000× [1.000, 1.000] | 1 → 1 | 1.000× [1.000, 1.000] | 7 |
| Picco RSS del processo a fine telemetria | MiB | 56,594 → 56,547 | 0.999× [0.999, 0.999] | 56,484 → 56,500 | 1.000× [1.000, 1.000] | 45,656 |
| Intervallo wall della telemetria | s | 4,987 → 4,870 | 0.977× [0.977, 0.977] | 5,221 → 8,083 | 1.548× [1.548, 1.548] | 7,047 |


## Automatic bounded small checkpoint prefixes

Three fresh-process repetitions of each profile and source/option. The single-writer mixed profile
alternates point UPDATE, DELETE and INSERT on distinct keys in separate transactions, with an exact
point visibility read after each acknowledgement. Both requested native placements are verified before
measurement; the external reference uses its one matched layout. Single-commit controls measure
one UPDATE and an explicit checkpoint. The two bulk controls use the exact integer fixture and
all-cell verification of the earlier staged bulk campaign. All workloads verify all rows after reopen.
The setup seed and optional consolidation are outside the measured interval.

Acknowledgement and prepared/read time are summed across the measured operations. For mixed
workloads, the combined commit/checkpoint time sums commit intervals and the final checkpoint;
for bulk it measures the whole commit-to-checkpoint interval. Total includes preparation, visibility
reads and explicit checkpoint. RSS is the process high-water mark at the end of the measured
interval (including setup). Attributed writes span the measured work, including checkpoint.

| Workload | Layout | Rows | Writes | Columns | Arm | Prepare ms | Ack ms | Ack P50 ms | Ack P99 ms | Point read ms | Checkpoint ms | Combined ms | Total ms | Reopen ms | Throughput/s |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | prior-default | 2.232 | 14.362 | 14.362 | 14.362 | 0.102 | 0.000 | 14.362 | 16.636 | 0.133 | 60.109 |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 2.211 | 7.199 | 7.199 | 7.199 | 0.090 | 7.780 | 14.979 | 17.281 | 0.137 | 57.868 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 2.186 | 16.013 | 16.013 | 16.013 | 0.104 | 0.000 | 16.013 | 18.334 | 0.141 | 54.543 |
| mixed | delta | 10,000 | 1 | 3 | prior-explicit | 2.206 | 8.002 | 8.002 | 8.002 | 0.082 | 7.896 | 15.130 | 17.414 | 0.133 | 57.425 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 2.226 | 7.217 | 7.217 | 7.217 | 0.088 | 7.796 | 15.052 | 17.353 | 0.134 | 57.627 |
| mixed | delta | 10,000 | 1 | 3 | reference | 0.017 | 7.299 | 7.299 | 7.299 | 0.019 | 4.010 | 11.310 | 11.351 | 0.410 | 88.099 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-default | 2.405 | 14.962 | 14.962 | 14.962 | 0.092 | 0.000 | 14.963 | 17.471 | 0.139 | 57.237 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 2.413 | 7.152 | 7.152 | 7.152 | 0.085 | 7.808 | 14.941 | 17.333 | 0.131 | 57.693 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 2.399 | 15.639 | 15.639 | 15.639 | 0.090 | 0.000 | 15.639 | 18.135 | 0.150 | 55.142 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-explicit | 2.403 | 6.975 | 6.975 | 6.975 | 0.079 | 7.836 | 14.774 | 17.307 | 0.142 | 57.780 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 2.410 | 7.042 | 7.042 | 7.042 | 0.082 | 7.878 | 14.920 | 17.416 | 0.142 | 57.417 |
| mixed | consolidated | 10,000 | 1 | 3 | reference | 0.019 | 8.199 | 8.199 | 8.199 | 0.017 | 4.028 | 12.182 | 12.220 | 0.411 | 81.830 |
| mixed | delta | 10,000 | 24 | 3 | prior-default | 4.938 | 267.521 | 10.813 | 14.388 | 15.190 | 0.001 | 267.521 | 288.199 | 0.389 | 83.276 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 3.902 | 131.767 | 3.873 | 15.849 | 11.073 | 7.651 | 140.377 | 155.408 | 0.195 | 154.432 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 3.668 | 267.634 | 10.935 | 16.056 | 9.466 | 0.001 | 267.634 | 279.241 | 0.361 | 85.947 |
| mixed | delta | 10,000 | 24 | 3 | prior-explicit | 4.019 | 238.152 | 7.960 | 15.763 | 11.929 | 3.766 | 241.917 | 258.408 | 0.337 | 92.877 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 3.848 | 136.360 | 4.166 | 16.816 | 9.728 | 6.857 | 143.217 | 160.222 | 0.618 | 149.792 |
| mixed | delta | 10,000 | 24 | 3 | reference | 0.200 | 94.479 | 3.941 | 8.009 | 0.353 | 4.132 | 98.611 | 99.191 | 0.795 | 241.957 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-default | 9.521 | 268.365 | 10.784 | 15.913 | 11.157 | 0.001 | 268.366 | 289.560 | 0.260 | 82.884 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 8.649 | 128.221 | 3.865 | 16.357 | 5.575 | 10.789 | 140.073 | 155.260 | 0.218 | 154.580 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 9.583 | 272.199 | 10.833 | 15.884 | 12.215 | 0.001 | 272.200 | 293.312 | 0.637 | 81.824 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-explicit | 9.724 | 230.792 | 7.839 | 18.925 | 11.421 | 3.849 | 234.640 | 257.225 | 0.547 | 93.303 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 8.446 | 133.471 | 3.874 | 16.231 | 5.662 | 10.923 | 143.999 | 158.383 | 0.259 | 151.531 |
| mixed | consolidated | 10,000 | 24 | 3 | reference | 0.173 | 88.763 | 3.900 | 8.060 | 0.278 | 4.209 | 92.965 | 93.343 | 0.672 | 257.115 |
| mixed | delta | 100,000 | 24 | 3 | prior-default | 22.456 | 266.769 | 10.888 | 13.821 | 46.411 | 0.000 | 266.770 | 335.644 | 0.191 | 71.504 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 22.521 | 124.966 | 3.855 | 15.595 | 44.544 | 7.828 | 132.770 | 200.003 | 0.174 | 119.998 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 22.745 | 262.867 | 10.935 | 14.701 | 45.494 | 0.001 | 262.868 | 332.142 | 0.235 | 72.258 |
| mixed | delta | 100,000 | 24 | 3 | prior-explicit | 22.594 | 237.398 | 7.900 | 14.941 | 45.219 | 3.911 | 241.309 | 309.165 | 0.202 | 77.628 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 22.665 | 126.602 | 3.887 | 15.679 | 45.247 | 7.821 | 133.618 | 201.277 | 0.201 | 119.239 |
| mixed | delta | 100,000 | 24 | 3 | reference | 0.152 | 94.943 | 3.967 | 8.070 | 0.212 | 4.059 | 99.002 | 99.373 | 0.514 | 241.514 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-default | 66.684 | 307.819 | 10.952 | 48.770 | 46.060 | 0.001 | 307.820 | 421.000 | 0.281 | 57.007 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 70.104 | 174.853 | 3.900 | 58.462 | 44.982 | 10.882 | 185.597 | 301.104 | 0.274 | 79.707 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 69.657 | 306.276 | 10.951 | 48.554 | 47.792 | 0.001 | 306.277 | 420.731 | 0.296 | 57.044 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-explicit | 68.592 | 269.851 | 8.328 | 52.113 | 44.460 | 3.053 | 272.904 | 384.704 | 0.283 | 62.386 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 70.983 | 169.017 | 3.894 | 55.534 | 44.153 | 10.922 | 180.905 | 297.304 | 0.254 | 80.725 |
| mixed | consolidated | 100,000 | 24 | 3 | reference | 0.149 | 91.822 | 3.957 | 8.130 | 0.211 | 4.105 | 95.962 | 96.336 | 0.516 | 249.128 |
| bulk | — | 1,000 | 1 | 3 | prior-default | 1.438 | 16.474 | 16.474 | 16.474 | 0.000 | 0.000 | 16.479 | 17.922 | 0.194 | 55,795.915 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 1.424 | 9.452 | 9.452 | 9.452 | 0.000 | 7.829 | 17.285 | 18.714 | 0.194 | 53,434.979 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 1.367 | 17.424 | 17.424 | 17.424 | 0.000 | 0.000 | 17.428 | 18.912 | 0.186 | 52,877.180 |
| bulk | — | 1,000 | 1 | 3 | prior-explicit | 1.440 | 9.084 | 9.084 | 9.084 | 0.000 | 6.846 | 16.422 | 17.795 | 0.183 | 56,196.612 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 1.395 | 9.512 | 9.512 | 9.512 | 0.000 | 7.804 | 16.477 | 17.871 | 0.209 | 55,955.926 |
| bulk | — | 1,000 | 1 | 3 | reference | 0.507 | 7.611 | 7.611 | 7.611 | 0.000 | 4.042 | 11.656 | 12.168 | 0.423 | 82,184.463 |
| bulk | — | 10,000 | 1 | 30 | prior-default | 30.382 | 23.429 | 23.429 | 23.429 | 0.000 | 0.001 | 23.433 | 54.462 | 0.211 | 183,615.386 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 30.893 | 23.610 | 23.610 | 23.610 | 0.000 | 0.001 | 23.616 | 54.453 | 0.200 | 183,645.174 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 30.546 | 23.007 | 23.007 | 23.007 | 0.000 | 0.000 | 23.012 | 53.532 | 0.203 | 186,803.718 |
| bulk | — | 10,000 | 1 | 30 | prior-explicit | 31.470 | 20.160 | 20.160 | 20.160 | 0.000 | 4.163 | 23.953 | 55.808 | 0.198 | 179,185.513 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 30.933 | 18.720 | 18.720 | 18.720 | 0.000 | 4.131 | 22.855 | 53.855 | 0.198 | 185,683.781 |
| bulk | — | 10,000 | 1 | 30 | reference | 29.653 | 10.450 | 10.450 | 10.450 | 0.000 | 5.157 | 15.543 | 45.446 | 0.451 | 220,041.368 |

| Workload | Layout | Rows | Writes | Columns | Arm | Peak RSS MiB | Attributed writes MiB | WAL bytes before checkpoint | Main file MiB |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | prior-default | 9.500 | 0.145 | 0 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 9.578 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 9.578 | 0.145 | 0 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | prior-explicit | 9.500 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 9.547 | 0.156 | 32,768 | 1.031 |
| mixed | delta | 10,000 | 1 | 3 | reference | 6.891 | 0.027 | 4,152 | 0.133 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-default | 9.812 | 0.145 | 0 | 2.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 9.859 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 9.891 | 0.145 | 0 | 2.000 |
| mixed | consolidated | 10,000 | 1 | 3 | prior-explicit | 9.844 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 9.859 | 0.156 | 32,768 | 2.016 |
| mixed | consolidated | 10,000 | 1 | 3 | reference | 6.875 | 0.027 | 4,152 | 0.133 |
| mixed | delta | 10,000 | 24 | 3 | prior-default | 10.250 | 3.906 | 0 | 3.562 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 10.281 | 3.859 | 16,384 | 3.922 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 10.359 | 3.906 | 0 | 3.562 |
| mixed | delta | 10,000 | 24 | 3 | prior-explicit | 10.312 | 4.125 | 65,536 | 3.672 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 10.344 | 3.859 | 16,384 | 3.922 |
| mixed | delta | 10,000 | 24 | 3 | reference | 6.906 | 0.355 | 98,912 | 0.133 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-default | 10.609 | 5.984 | 0 | 5.281 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 10.438 | 5.953 | 212,992 | 5.656 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 10.578 | 5.984 | 0 | 5.281 |
| mixed | consolidated | 10,000 | 24 | 3 | prior-explicit | 10.594 | 6.203 | 65,536 | 5.422 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 10.375 | 5.953 | 212,992 | 5.656 |
| mixed | consolidated | 10,000 | 24 | 3 | reference | 6.875 | 0.355 | 98,912 | 0.133 |
| mixed | delta | 100,000 | 24 | 3 | prior-default | 14.141 | 4.156 | 0 | 10.375 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 14.203 | 3.984 | 32,768 | 10.734 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 14.234 | 4.156 | 0 | 10.375 |
| mixed | delta | 100,000 | 24 | 3 | prior-explicit | 14.156 | 4.250 | 81,920 | 10.484 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 14.281 | 3.984 | 32,768 | 10.734 |
| mixed | delta | 100,000 | 24 | 3 | reference | 8.625 | 0.359 | 107,152 | 1.480 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-default | 14.469 | 31.598 | 0 | 26.438 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 14.516 | 31.438 | 262,144 | 26.797 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 14.516 | 31.598 | 0 | 26.438 |
| mixed | consolidated | 100,000 | 24 | 3 | prior-explicit | 14.531 | 31.688 | 81,920 | 26.562 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 14.484 | 31.438 | 262,144 | 26.797 |
| mixed | consolidated | 100,000 | 24 | 3 | reference | 8.625 | 0.359 | 107,152 | 1.480 |
| bulk | — | 1,000 | 1 | 3 | prior-default | 8.000 | 0.332 | 0 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 7.984 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 7.984 | 0.332 | 0 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | prior-explicit | 8.016 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 7.969 | 0.332 | 81,920 | 0.312 |
| bulk | — | 1,000 | 1 | 3 | reference | 6.672 | 0.055 | 24,752 | 0.023 |
| bulk | — | 10,000 | 1 | 30 | prior-default | 11.531 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 11.562 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 11.547 | 5.574 | 0 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | prior-explicit | 11.547 | 5.574 | 1,411,248 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 11.547 | 5.574 | 1,411,248 | 1.453 |
| bulk | — | 10,000 | 1 | 30 | reference | 8.125 | 1.848 | 968,232 | 0.918 |

| Workload | Layout | Rows | Writes | Columns | Arm | Paired ack ratio | Paired combined ratio | Paired total ratio | Paired RSS ratio | Paired writes ratio |
| --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| mixed | delta | 10,000 | 1 | 3 | candidate-default | 0.501 | 1.043 | 1.039 | 1.010 | 1.081 |
| mixed | delta | 10,000 | 1 | 3 | candidate-immediate | 1.083 | 1.083 | 1.071 | 1.007 | 1.000 |
| mixed | delta | 10,000 | 1 | 3 | candidate-explicit | 0.882 | 0.995 | 0.997 | 1.005 | 1.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-default | 0.476 | 0.995 | 0.992 | 1.005 | 1.081 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-immediate | 1.064 | 1.064 | 1.056 | 1.008 | 1.000 |
| mixed | consolidated | 10,000 | 1 | 3 | candidate-explicit | 1.135 | 1.064 | 1.056 | 1.002 | 1.000 |
| mixed | delta | 10,000 | 24 | 3 | candidate-default | 0.494 | 0.522 | 0.541 | 1.003 | 0.988 |
| mixed | delta | 10,000 | 24 | 3 | candidate-immediate | 1.000 | 1.000 | 0.969 | 1.011 | 1.000 |
| mixed | delta | 10,000 | 24 | 3 | candidate-explicit | 0.550 | 0.571 | 0.602 | 1.003 | 0.936 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-default | 0.478 | 0.518 | 0.533 | 0.984 | 0.995 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-immediate | 1.000 | 1.000 | 1.006 | 0.997 | 1.000 |
| mixed | consolidated | 10,000 | 24 | 3 | candidate-explicit | 0.548 | 0.579 | 0.604 | 0.985 | 0.960 |
| mixed | delta | 100,000 | 24 | 3 | candidate-default | 0.470 | 0.500 | 0.596 | 1.006 | 0.959 |
| mixed | delta | 100,000 | 24 | 3 | candidate-immediate | 0.983 | 0.983 | 0.990 | 1.007 | 1.000 |
| mixed | delta | 100,000 | 24 | 3 | candidate-explicit | 0.537 | 0.560 | 0.657 | 1.011 | 0.938 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-default | 0.555 | 0.591 | 0.702 | 1.003 | 0.995 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-immediate | 1.002 | 1.002 | 1.002 | 1.003 | 1.000 |
| mixed | consolidated | 100,000 | 24 | 3 | candidate-explicit | 0.618 | 0.650 | 0.758 | 0.997 | 0.992 |
| bulk | — | 1,000 | 1 | 3 | candidate-default | 0.584 | 1.057 | 1.050 | 0.996 | 1.000 |
| bulk | — | 1,000 | 1 | 3 | candidate-immediate | 1.055 | 1.055 | 1.052 | 0.996 | 1.000 |
| bulk | — | 1,000 | 1 | 3 | candidate-explicit | 0.997 | 1.003 | 1.004 | 0.996 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-default | 0.990 | 0.990 | 1.000 | 1.003 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-immediate | 0.953 | 0.953 | 0.983 | 1.001 | 1.000 |
| bulk | — | 10,000 | 1 | 30 | candidate-explicit | 0.947 | 0.954 | 0.981 | 1.000 | 1.000 |

Paired ratios are the median of repetition-matched candidate divided by prior observations.
Explicit prior and candidate arms select the existing broader deferred option; the candidate
immediate control disables automatic small selection. Both default arms use their respective
source defaults. The process-loss and native transfer witnesses are separate correctness evidence.


## Checked BIGINT-pair index refinement, reopen profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

The original reopen profile issues no query after acknowledgement until the owner closes and reopens, with no untimed write admission before the measured UPDATE.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 13.0265 | 13.4218 | 12.8897 | 0.9894 | 1.0685 |
| reopen_ms | 0.2333 | 0.2096 | 0.4473 | 0.9118 | 0.4731 |
| hit_us | 14.6250 | 14.6665 | 5.7500 | 1.0049 | 2.5507 |
| miss_ms | 0.0019 | 0.0018 | 0.0050 | 0.9662 | 0.3617 |
| first_miss_ms | 0.0833 | 0.0824 | 0.0053 | 0.9885 | 15.5689 |
| later_miss_us | 1.5000 | 1.5000 | 4.9580 | 1.0240 | 0.3077 |
| update_prepare_ms | 1.6701 | 0.5355 | 0.0155 | 0.3206 | 35.9972 |
| update_durable_ms | 16.3713 | 11.5434 | 10.9163 | 0.7051 | 1.0439 |
| delete_prepare_ms | 1.2514 | 0.0845 | 0.0110 | 0.0675 | 7.4012 |
| delete_durable_ms | 10.8752 | 11.7287 | 10.9888 | 1.0261 | 0.9963 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5000 | 0.5156 | 0.0391 | 1.0312 | 13.2000 |
| peak_rss_mib | 8.7344 | 8.6719 | 7.0938 | 0.9964 | 1.2252 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8125 | 0.7812 | 0.2070 | 0.9615 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 22.1705 | 21.9146 | 18.0954 | 1.0303 | 1.2111 |
| reopen_ms | 0.2109 | 0.1998 | 0.4498 | 0.9473 | 0.4433 |
| hit_us | 15.6250 | 16.7500 | 7.0410 | 1.0165 | 2.3094 |
| miss_ms | 0.0021 | 0.0022 | 0.0049 | 1.0188 | 0.4463 |
| first_miss_ms | 0.6022 | 0.6012 | 0.0055 | 0.9983 | 111.0061 |
| later_miss_us | 1.6250 | 1.6250 | 4.8750 | 1.0538 | 0.3391 |
| update_prepare_ms | 12.1023 | 3.9228 | 0.0159 | 0.3241 | 247.1077 |
| update_durable_ms | 16.8798 | 12.0009 | 10.8119 | 0.7110 | 1.1520 |
| delete_prepare_ms | 8.2239 | 0.0845 | 0.0168 | 0.0103 | 4.9717 |
| delete_durable_ms | 11.8977 | 11.7309 | 11.0041 | 0.9106 | 1.0661 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2500 | 1.2656 | 0.2617 | 1.0125 | 4.8358 |
| peak_rss_mib | 10.4688 | 10.5156 | 7.4219 | 1.0045 | 1.4177 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 3.7969 | 2.8711 | 0.6367 | 0.7562 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 100.1615 | 101.0252 | 76.8413 | 1.0041 | 1.3250 |
| reopen_ms | 0.2890 | 0.2740 | 0.5006 | 0.9279 | 0.5284 |
| hit_us | 15.4790 | 15.2710 | 7.8540 | 0.9959 | 1.9444 |
| miss_ms | 0.0025 | 0.0024 | 0.0052 | 0.9262 | 0.4530 |
| first_miss_ms | 5.7979 | 5.8228 | 0.0079 | 1.0043 | 713.0531 |
| later_miss_us | 1.8330 | 1.7910 | 4.9580 | 0.9552 | 0.3614 |
| update_prepare_ms | 115.0357 | 40.6812 | 0.0201 | 0.3498 | 2,003.5208 |
| update_durable_ms | 17.0520 | 15.0843 | 11.7818 | 0.9046 | 1.2812 |
| delete_prepare_ms | 73.9466 | 0.0943 | 0.0182 | 0.0013 | 5.4488 |
| delete_durable_ms | 14.5756 | 11.8803 | 11.9698 | 0.8097 | 0.9920 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7500 | 8.7656 | 2.8750 | 1.0018 | 3.0489 |
| peak_rss_mib | 14.3594 | 14.3594 | 9.5625 | 0.9989 | 1.5016 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 41.0352 | 30.6055 | 5.9141 | 0.7458 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| load_ms | 794.7765 | 815.8487 | 720.8765 | 1.0247 | 1.1317 |
| reopen_ms | 0.3083 | 0.3086 | 0.6419 | 1.0816 | 0.5030 |
| hit_us | 20.3545 | 20.5835 | 8.1460 | 1.0082 | 2.5192 |
| miss_ms | 0.0103 | 0.0103 | 0.0052 | 0.9960 | 1.9637 |
| first_miss_ms | 61.5598 | 61.7641 | 0.0057 | 1.0002 | 10,681.9814 |
| later_miss_us | 1.9580 | 2.0410 | 5.1250 | 1.0424 | 0.3937 |
| update_prepare_ms | 1,248.2574 | 478.4673 | 0.0248 | 0.3807 | 19,267.3979 |
| update_durable_ms | 20.8889 | 16.8549 | 10.9706 | 0.7584 | 1.4865 |
| delete_prepare_ms | 745.2573 | 0.1141 | 0.0201 | 0.0002 | 5.6688 |
| delete_durable_ms | 15.4880 | 11.8835 | 11.0060 | 0.7984 | 1.0743 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0469 | 84.0625 | 29.3867 | 1.0002 | 2.8606 |
| peak_rss_mib | 14.3906 | 14.4219 | 9.5781 | 1.0033 | 1.5057 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 324.5703 | 219.7109 | 85.3047 | 0.6769 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-summary.csv) · [Commands](pair-commands.jsonl) · [Environment](pair-environment.json).


## Checked BIGINT-pair index refinement, retained-checkpoint profile

36 exact observations over 3 matched triplets per scale.
Three nonnullable BIGINT columns. The declared pair is (b,a), with a repeating trailing coordinate, and each seed is strictly increasing in declared key order.
The load boundary includes one transaction and an explicit durable checkpoint. Each file closes and reopens before a warmup hit, 32 distinct successful point reads and four absent trailing coordinates. The first miss and median of subsequent misses are separately reported. The retained original fixture repeats the same absent tuple at these scales because the tested leading coordinate remains in one group. Two individual transactions update one key and delete one row, each followed by an explicit checkpoint. The full ordered relation is checked cell-by-cell outside these measured intervals. At 1M rows the exact oracle uses disjoint leading-key windows of at most 32,768 seed rows to fit public query limits.
The reference uses the existing WAL FULL, fullfsync and checkpoint-fullfsync adapter. Native observations use one worker and default durable options. Main extents are logical file sizes and RSS is the process peak over the measured phases up to the final checkpoint. Ratios compare matched observations.

After reopening and completing the original read probes, a transaction executes an exact missing-pair DELETE and rolls back. That separate setup latency includes checkpoint admission and the absent mutation. The subsequent timed successful mutations reuse the retained owner, with unchanged persistent extent before their start. Compare within this profile.

### 1,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 1.6505 | 0.4676 | 0.0122 | 0.2827 | 38.3014 |
| load_ms | 12.9925 | 13.8727 | 12.0258 | 0.9264 | 1.0740 |
| reopen_ms | 0.2110 | 0.2233 | 0.4477 | 1.0163 | 0.5238 |
| hit_us | 14.6665 | 14.7500 | 5.8540 | 1.0057 | 2.5196 |
| miss_ms | 0.0018 | 0.0019 | 0.0051 | 1.0458 | 0.3756 |
| first_miss_ms | 0.0836 | 0.0815 | 0.0053 | 1.0005 | 15.5238 |
| later_miss_us | 1.5000 | 1.5420 | 4.9170 | 1.0000 | 0.3136 |
| update_prepare_ms | 1.0794 | 0.0631 | 0.0149 | 0.0584 | 4.0111 |
| update_durable_ms | 15.3521 | 11.2602 | 11.0178 | 0.8526 | 1.0281 |
| delete_prepare_ms | 1.2124 | 0.1051 | 0.0182 | 0.0867 | 5.8193 |
| delete_durable_ms | 10.7330 | 10.8873 | 10.0490 | 1.0116 | 0.9922 |
| loaded_mib | 0.2500 | 0.2500 | 0.0391 | 1.0000 | 6.4000 |
| mutated_mib | 0.5000 | 0.5156 | 0.0391 | 1.0312 | 13.2000 |
| peak_rss_mib | 8.7500 | 8.6719 | 7.0781 | 0.9911 | 1.2235 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 0.8438 | 0.7812 | 0.2070 | 0.9259 | 3.7736 |

### 10,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 11.8231 | 3.8571 | 0.0125 | 0.3281 | 311.1494 |
| load_ms | 21.0567 | 19.7481 | 15.8507 | 0.9379 | 1.2459 |
| reopen_ms | 0.2154 | 0.2110 | 0.4230 | 0.9799 | 0.4779 |
| hit_us | 16.6875 | 15.9995 | 6.8755 | 0.9973 | 2.2309 |
| miss_ms | 0.0019 | 0.0021 | 0.0049 | 1.0754 | 0.4127 |
| first_miss_ms | 0.6093 | 0.5887 | 0.0055 | 0.9662 | 106.2460 |
| later_miss_us | 1.5830 | 1.5830 | 4.9170 | 1.0266 | 0.3226 |
| update_prepare_ms | 7.7540 | 0.0580 | 0.0167 | 0.0075 | 3.4622 |
| update_durable_ms | 14.8024 | 11.0946 | 10.9574 | 0.7495 | 0.9684 |
| delete_prepare_ms | 7.7410 | 0.0948 | 0.0188 | 0.0125 | 4.8405 |
| delete_durable_ms | 10.5036 | 10.9238 | 11.9949 | 1.0630 | 0.9084 |
| loaded_mib | 1.0000 | 1.0000 | 0.2617 | 1.0000 | 3.8209 |
| mutated_mib | 1.2500 | 1.2656 | 0.2617 | 1.0125 | 4.8358 |
| peak_rss_mib | 10.5312 | 10.4844 | 7.4531 | 0.9955 | 1.4088 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 4.2773 | 2.8711 | 0.6367 | 0.6712 | 4.5092 |

### 100,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 113.7753 | 40.6042 | 0.0114 | 0.3569 | 3,495.1498 |
| load_ms | 101.8208 | 98.8355 | 76.2412 | 0.9730 | 1.2964 |
| reopen_ms | 0.2837 | 0.2740 | 0.4954 | 0.9670 | 0.5532 |
| hit_us | 15.6875 | 15.4995 | 7.1250 | 0.9813 | 2.1754 |
| miss_ms | 0.0025 | 0.0026 | 0.0051 | 0.9691 | 0.4807 |
| first_miss_ms | 5.8407 | 5.8672 | 0.0073 | 1.0050 | 755.9194 |
| later_miss_us | 1.7920 | 1.7080 | 5.0420 | 0.9531 | 0.3202 |
| update_prepare_ms | 71.0593 | 0.0673 | 0.0172 | 0.0009 | 4.0244 |
| update_durable_ms | 18.1866 | 16.9169 | 8.9244 | 0.9097 | 1.9034 |
| delete_prepare_ms | 73.3593 | 0.1033 | 0.0138 | 0.0014 | 7.3533 |
| delete_durable_ms | 12.4716 | 8.9504 | 11.0334 | 0.7584 | 0.8958 |
| loaded_mib | 8.5000 | 8.5000 | 2.8750 | 1.0000 | 2.9565 |
| mutated_mib | 8.7500 | 8.7656 | 2.8750 | 1.0018 | 3.0489 |
| peak_rss_mib | 14.4375 | 14.3281 | 9.5625 | 0.9924 | 1.4976 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 46.2500 | 30.6055 | 5.9141 | 0.6617 | 5.1750 |

### 1,000,000 input rows

| Indicator | V3 prior | V3 candidate | Reference | Candidate/prior | Candidate/reference |
| --- | ---: | ---: | ---: | ---: | ---: |
| checkpoint_warmup_ms | 1,184.2941 | 480.7812 | 0.0134 | 0.4055 | 35,791.2940 |
| load_ms | 797.1475 | 785.2042 | 723.8506 | 0.9872 | 1.0792 |
| reopen_ms | 0.3193 | 0.3079 | 0.6179 | 0.9644 | 0.4983 |
| hit_us | 20.6045 | 20.3750 | 7.6245 | 0.9847 | 2.7324 |
| miss_ms | 0.0100 | 0.0079 | 0.0050 | 0.8119 | 1.5744 |
| first_miss_ms | 62.4020 | 60.1835 | 0.0057 | 0.9644 | 10,466.7028 |
| later_miss_us | 1.9580 | 2.0840 | 5.0420 | 1.0000 | 0.4066 |
| update_prepare_ms | 695.7399 | 0.1071 | 0.0206 | 0.0002 | 4.7428 |
| update_durable_ms | 21.4724 | 14.5116 | 11.0198 | 0.6758 | 1.3169 |
| delete_prepare_ms | 705.5438 | 0.1072 | 0.0229 | 0.0002 | 4.7965 |
| delete_durable_ms | 16.8420 | 11.9054 | 10.9485 | 0.6998 | 1.1665 |
| loaded_mib | 83.7344 | 83.7344 | 29.3867 | 1.0000 | 2.8494 |
| mutated_mib | 84.0469 | 84.0625 | 29.3867 | 1.0002 | 2.8606 |
| peak_rss_mib | 14.4219 | 14.4219 | 9.5312 | 1.0000 | 1.5148 |
| process_disk_reads_mib | 0.0000 | 0.0000 | 0.0000 | — | — |
| process_disk_writes_mib | 377.0117 | 219.7109 | 85.3047 | 0.5828 | 2.5756 |

[Accepted observations](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-raw.jsonl) · [Paired statistics](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/pair-retained-checkpoint-summary.csv) · [Commands](pair-retained-checkpoint-commands.jsonl) · [Environment](pair-retained-checkpoint-environment.json).


## Checked projected dense ranges and independent JOIN pipelines

Three paired fresh read processes for each shape and arm. Fixture setup runs in separate processes.
Each read checks every ordered emitted BIGINT pair against its independent formula.
The first query is the first call on a newly opened owner; the host page cache is not cleared.
Warm latency is the median of seven calls per process, then the median of three process observations.
The narrow window returns 32 rows at varying input coordinates. The broad window returns every source row.
The original broad and narrow shape joins a six-lane derived source to two two-lane dimensions.
The projected JOIN control requires only its original id and bucket lanes. The direct ordered projection selects id and v2.
Peak RSS is measured within the read subprocess. I/O includes query scratch and other attributed writes.
Ratios are medians of the three paired ratios; lower latency, RSS and I/O ratios indicate smaller cost.

| Source rows | Shape | Indicator | Prior delta | Candidate delta | Reference | Candidate consolidated | Prior consolidated | Delta ratio | Consolidated ratio |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | narrow | cold_ms | 0.404458 | 0.395542 | 0.0835 | 0.543208 | 0.491667 | 0.979324 | 1.04678 |
| 1000 | narrow | warm_ms | 0.042 | 0.045958 | 0.027375 | 0.084792 | 0.084334 | 1.09424 | 1.01472 |
| 1000 | narrow | reopen_ms | 0.29575 | 0.27325 | 0.816917 | 0.277917 | 0.28875 | 0.93141 | 0.949638 |
| 1000 | narrow | peak_rss_mib | 7.42188 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 0.997895 | 1.00615 |
| 1000 | narrow | current_rss_mib | 7.42188 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 0.997895 | 1.00615 |
| 1000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | broad | cold_ms | 1.53158 | 1.44754 | 0.395375 | 1.601 | 1.60508 | 0.916338 | 0.99332 |
| 1000 | broad | warm_ms | 1.07154 | 1.09088 | 0.3115 | 1.16542 | 1.1335 | 1.0103 | 0.995139 |
| 1000 | broad | reopen_ms | 0.313333 | 0.299125 | 0.730959 | 0.294416 | 0.322125 | 0.927263 | 0.904928 |
| 1000 | broad | peak_rss_mib | 8.34375 | 8.375 | 6.73438 | 8.5625 | 8.60938 | 1.00375 | 0.998185 |
| 1000 | broad | current_rss_mib | 8.34375 | 8.375 | 6.73438 | 8.5625 | 8.60938 | 1.00375 | 0.998185 |
| 1000 | broad | disk_write_mib | 0.5 | 0.5 | 0 | 0.5 | 0.5 | 1 | 1 |
| 1000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | cold_ms | 0.333208 | 0.356 | 0.0815 | 0.440375 | 0.458209 | 0.982993 | 0.984936 |
| 1000 | narrow_projected_join | warm_ms | 0.037333 | 0.035333 | 0.025959 | 0.059792 | 0.06125 | 0.964724 | 0.974876 |
| 1000 | narrow_projected_join | reopen_ms | 0.279 | 0.267708 | 0.768959 | 0.2825 | 0.287917 | 0.967742 | 0.982922 |
| 1000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.32812 | 6.54688 | 7.51562 | 7.57812 | 1.00214 | 0.991753 |
| 1000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.32812 | 6.54688 | 7.51562 | 7.57812 | 1.00214 | 0.991753 |
| 1000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | cold_ms | 0.209208 | 0.241458 | 0.044958 | 0.300625 | 0.306834 | 1.20956 | 0.979764 |
| 1000 | narrow_ordered_projection | warm_ms | 0.078167 | 0.019625 | 0.013 | 0.040792 | 0.040916 | 0.253046 | 0.975115 |
| 1000 | narrow_ordered_projection | reopen_ms | 0.26375 | 0.256916 | 0.852959 | 0.273666 | 0.30175 | 0.974089 | 0.90693 |
| 1000 | narrow_ordered_projection | peak_rss_mib | 6.84375 | 6.90625 | 6.5 | 7.07812 | 7.07812 | 1.00913 | 1 |
| 1000 | narrow_ordered_projection | current_rss_mib | 6.84375 | 6.90625 | 6.5 | 7.07812 | 7.07812 | 1.00913 | 1 |
| 1000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 1000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | cold_ms | 0.893583 | 0.911125 | 0.077334 | 1.30417 | 1.32233 | 1.03709 | 0.983584 |
| 10000 | narrow | warm_ms | 0.03825 | 0.041333 | 0.030666 | 0.081708 | 0.082417 | 1.12342 | 1.0277 |
| 10000 | narrow | reopen_ms | 0.243791 | 0.232833 | 0.6975 | 0.2395 | 0.26075 | 0.977776 | 0.935345 |
| 10000 | narrow | peak_rss_mib | 7.3125 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 1.01068 | 1.00205 |
| 10000 | narrow | current_rss_mib | 7.3125 | 7.40625 | 6.57812 | 7.64062 | 7.625 | 1.01068 | 1.00205 |
| 10000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | broad | cold_ms | 10.7517 | 11.0205 | 3.43675 | 11.8488 | 11.6328 | 1.025 | 1.00752 |
| 10000 | broad | warm_ms | 9.87538 | 9.97942 | 2.94608 | 10.6597 | 10.5448 | 1.01054 | 1.00153 |
| 10000 | broad | reopen_ms | 0.306916 | 0.347542 | 0.823708 | 0.348291 | 0.358 | 1.17187 | 0.987751 |
| 10000 | broad | peak_rss_mib | 9.46875 | 9.48438 | 8.21875 | 9.6875 | 9.6875 | 1.00165 | 1.00162 |
| 10000 | broad | current_rss_mib | 9.46875 | 9.48438 | 8.21875 | 9.6875 | 9.6875 | 1.00165 | 1.00162 |
| 10000 | broad | disk_write_mib | 10.2812 | 10.2812 | 0 | 10.2812 | 10.2812 | 1 | 1 |
| 10000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | cold_ms | 0.912083 | 0.924292 | 0.075208 | 1.16346 | 1.26933 | 1.00736 | 0.924771 |
| 10000 | narrow_projected_join | warm_ms | 0.040292 | 0.037333 | 0.029291 | 0.059958 | 0.060125 | 0.964478 | 0.995798 |
| 10000 | narrow_projected_join | reopen_ms | 0.259208 | 0.260041 | 0.720625 | 0.244042 | 0.265958 | 0.963248 | 0.954998 |
| 10000 | narrow_projected_join | peak_rss_mib | 7.32812 | 7.32812 | 6.57812 | 7.54688 | 7.59375 | 1.00428 | 0.993827 |
| 10000 | narrow_projected_join | current_rss_mib | 7.32812 | 7.32812 | 6.57812 | 7.54688 | 7.59375 | 1.00428 | 0.993827 |
| 10000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | cold_ms | 0.846792 | 0.773666 | 0.040834 | 0.960708 | 1.15292 | 1.00021 | 0.835259 |
| 10000 | narrow_ordered_projection | warm_ms | 0.63925 | 0.01925 | 0.016458 | 0.041291 | 0.042042 | 0.0301134 | 0.978894 |
| 10000 | narrow_ordered_projection | reopen_ms | 0.268292 | 0.230042 | 0.733834 | 0.245875 | 0.25625 | 0.974507 | 0.959512 |
| 10000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.9375 | 6.54688 | 7.0625 | 7.09375 | 1.01376 | 0.995595 |
| 10000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.9375 | 6.54688 | 7.0625 | 7.09375 | 1.01376 | 0.995595 |
| 10000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 10000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | cold_ms | 7.45662 | 7.46575 | 0.093208 | 11.1452 | 11.0967 | 1.00122 | 1.00114 |
| 100000 | narrow | warm_ms | 0.0435 | 0.04525 | 0.031625 | 0.087959 | 0.084875 | 1.04789 | 1.02775 |
| 100000 | narrow | reopen_ms | 0.301208 | 0.281792 | 0.856958 | 0.297667 | 0.312459 | 0.933046 | 0.952659 |
| 100000 | narrow | peak_rss_mib | 7.34375 | 7.4375 | 6.57812 | 7.65625 | 7.5625 | 1.01062 | 1.0124 |
| 100000 | narrow | current_rss_mib | 7.34375 | 7.4375 | 6.57812 | 7.65625 | 7.5625 | 1.01062 | 1.0124 |
| 100000 | narrow | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | broad | cold_ms | 88.5544 | 84.6436 | 32.1352 | 95.0294 | 91.9109 | 0.98139 | 1.03393 |
| 100000 | broad | warm_ms | 84.1463 | 83.2814 | 30.3983 | 90.5667 | 90.389 | 0.989721 | 0.9964 |
| 100000 | broad | reopen_ms | 0.331542 | 0.314209 | 0.861083 | 0.356125 | 0.339375 | 0.917682 | 1.0895 |
| 100000 | broad | peak_rss_mib | 18.4531 | 18.4844 | 20.4219 | 18.7344 | 18.6875 | 1.00169 | 1.00167 |
| 100000 | broad | current_rss_mib | 18.4531 | 18.4844 | 20.4219 | 18.7344 | 18.6875 | 1.00169 | 1.00167 |
| 100000 | broad | disk_write_mib | 105.312 | 105.312 | 0 | 105.312 | 105.312 | 1 | 1 |
| 100000 | broad | disk_read_mib | 0 | 0 | 0 | 0 | 0.0351562 | — | 0 |
| 100000 | narrow_projected_join | cold_ms | 7.47233 | 7.40188 | 0.097334 | 9.39133 | 10.5119 | 0.989081 | 0.909578 |
| 100000 | narrow_projected_join | warm_ms | 0.039708 | 0.040333 | 0.029291 | 0.064 | 0.062584 | 0.938894 | 1.02792 |
| 100000 | narrow_projected_join | reopen_ms | 0.297416 | 0.288917 | 0.82325 | 0.298625 | 0.307542 | 0.934997 | 0.9813 |
| 100000 | narrow_projected_join | peak_rss_mib | 7.3125 | 7.3125 | 6.5625 | 7.5625 | 7.5625 | 1.00214 | 1.00207 |
| 100000 | narrow_projected_join | current_rss_mib | 7.3125 | 7.3125 | 6.5625 | 7.5625 | 7.5625 | 1.00214 | 1.00207 |
| 100000 | narrow_projected_join | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_projected_join | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | cold_ms | 7.55354 | 7.31108 | 0.051542 | 9.07679 | 10.7452 | 0.969435 | 0.844733 |
| 100000 | narrow_ordered_projection | warm_ms | 6.21817 | 0.020625 | 0.016292 | 0.044708 | 0.0445 | 0.00332787 | 1.00467 |
| 100000 | narrow_ordered_projection | reopen_ms | 0.27725 | 0.279958 | 0.866666 | 0.298625 | 0.29975 | 0.980913 | 0.996247 |
| 100000 | narrow_ordered_projection | peak_rss_mib | 6.8125 | 6.9375 | 6.53125 | 7.07812 | 7.04688 | 1.01602 | 1.00665 |
| 100000 | narrow_ordered_projection | current_rss_mib | 6.8125 | 6.9375 | 6.53125 | 7.07812 | 7.04688 | 1.01602 | 1.00665 |
| 100000 | narrow_ordered_projection | disk_write_mib | 0 | 0 | 0 | 0 | 0 | — | — |
| 100000 | narrow_ordered_projection | disk_read_mib | 0 | 0 | 0 | 0 | 0 | — | — |


## Diagnostica del caricamento consolidato da 1 GiB

Quattro coppie alternate, stesso profilo nativo Release, sorgenti e confini della matrice ordinaria. La singola coppia ordinaria misura 4,835→7,701 s. Le misure diagnostiche conservano tutti gli esiti e la loro ampiezza.

| Indicatore | Mediana precedente | Mediana candidato | Rapporto appaiato C/P [min, max] |
| --- | ---: | ---: | ---: |
| load_ns (s) | 0.897 | 0.903 | 1.006 [0.970, 1.013] |
| commit_checkpoint_ns (s) | 5.808 | 5.290 | 1.048 [0.768, 1.206] |
| load_wall_ns (s) | 7.793 | 6.995 | 0.997 [0.794, 1.079] |
| scan_wall_ns (s) | 0.404 | 0.411 | 1.008 [0.977, 1.059] |
| cpu_total_ns (s) | 3.464 | 3.528 | 1.018 [0.984, 1.038] |
| disk_write_bytes (MiB) | 4496.375 | 4496.750 | 1.000 [1.000, 1.000] |
| peak_rss_bytes (MiB) | 56.469 | 56.625 | 1.003 [0.986, 1.022] |

Il rapporto appaiato del caricamento completo è 0,997 [0,794, 1,079]. Il volume di scrittura attribuito rimane sostanzialmente identico. Il rallentamento della singola coppia ordinaria resta documentato; nelle quattro ripetizioni alternate non ricorre sistematicamente. Lo scostamento tra tempi di sincronizzazione e traffico di scrittura merita ulteriore studio.

[Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-raw.jsonl) · [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/large-diagnostic-summary.csv) · [Comandi](large-diagnostic-commands.jsonl) · [Ambiente](large-diagnostic-environment.json).
