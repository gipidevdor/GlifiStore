# GlifiStore V3 e motore SQL di riferimento

Questa campagna storica confronta tre configurazioni su una singola tabella durevole. Le 54 osservazioni complete coprono 6 dimensioni, tre processi per configurazione e un massimo di 1.000.000 di righe × 30 colonne. Tutte le query ammesse hanno prodotto i valori attesi.

## A 1.000.000 di righe × 30 colonne

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Pronto per leggere | **3,40 s** [3,36 s–3,42 s] | **3,52 s** [3,50 s–3,55 s] | **3,36 s** [3,36 s–3,39 s] |
| Commit fino al ritiro del WAL | **928,40 ms** [903,28 ms–933,68 ms] | **923,05 ms** [907,32 ms–926,15 ms] | **125,59 ms** [119,85 ms–126,15 ms] |
| Consolidamento | — | **136,00 ms** [129,17 ms–138,15 ms] | — |
| Riapertura | **1,04 s** [1,04 s–1,06 s] | **1,14 s** [1,14 s–1,14 s] | **1,10 ms** [1,02 ms–1,13 ms] |
| Picco RSS del processo | **1,22 GiB** [1,22 GiB–1,22 GiB] | **1,44 GiB** [1,44 GiB–1,44 GiB] | **11,56 MiB** [11,50 MiB–11,64 MiB] |
| Dimensione logica del file | **354,98 MiB** [354,98 MiB–354,98 MiB] | **355,05 MiB** [355,05 MiB–355,05 MiB] | **89,72 MiB** [89,72 MiB–89,72 MiB] |
| COUNT(*) a caldo | **500 ns** [500 ns–542 ns] | **541 ns** [500 ns–583 ns] | **24,11 ms** [23,88 ms–24,23 ms] |
| SUM con filtro a caldo | **4,14 ms** [4,12 ms–4,18 ms] | **82,75 µs** [79,75 µs–98,71 µs] | **60,31 ms** [59,08 ms–60,38 ms] |
| COUNT per gruppo a caldo | **24,40 ms** [24,36 ms–25,26 ms] | **569,21 µs** [564,58 µs–572,58 µs] | **213,12 ms** [211,59 ms–214,25 ms] |
| Ricerca per PK a caldo | **2,25 µs** [1,50 µs–4,88 µs] | **1,54 µs** [1,46 µs–3,79 µs] | **21,04 µs** [20,33 µs–21,96 µs] |
| Intervallo ordinato di 128 righe a caldo | **66,42 µs** [65,88 µs–68,25 µs] | **60,83 µs** [60,33 µs–63,25 µs] | **133,17 µs** [131,42 µs–134,88 µs] |

Ogni cella indica **mediana** [minimo–massimo]. I trattini indicano una fase che la configurazione non esegue. Le latenze a caldo usano prima la mediana delle cinque letture nello stesso processo e poi la mediana delle tre repliche indipendenti.

## Come leggere i risultati

- A 1.000.000 × 30 il consolidato riduce la latenza del SUM filtrato di un fattore 728,9× e del conteggio per gruppo di 372,2× rispetto al riferimento. Il conteggio senza filtri in GlifiStore può usare la cardinalità già disponibile del catalogo.
- Alla stessa dimensione il commit fino al ritiro del WAL costa 7,4× il tempo del riferimento in V3 delta. Il picco RSS è 107,8× quello del riferimento in modalità delta e 127,6× dopo il consolidamento.
- A 1.000.000 × 10 il profilo delta è pronto per le letture in un tempo 1,9× più breve del riferimento. A 30 colonne i tempi di preparazione sono vicini.
- Un UPDATE sul consolidato può ricostruire il delta prima del rollback. La tabella attribuisce il costo alla sequenza completa di transazione, UPDATE e rollback. L'apertura V3 carica e verifica il catalogo in RAM.

## Andamento per dimensione

| Righe × colonne | Tempo fino alla lettura V3 delta | V3 consolidato | Riferimento SQL | Picco RSS V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 10.000 × 30 | 76,95 ms | 97,22 ms | 52,44 ms | 18,70 MiB | 21,52 MiB | 8,30 MiB |
| 100.000 × 30 | 390,97 ms | 416,88 ms | 363,93 ms | 144,23 MiB | 167,19 MiB | 11,25 MiB |
| 300.000 × 30 | 1,06 s | 1,11 s | 1,04 s | 353,58 MiB | 422,47 MiB | 11,39 MiB |
| 1.000.000 × 30 | 3,40 s | 3,52 s | 3,36 s | 1,22 GiB | 1,44 GiB | 11,56 MiB |
| 100.000 × 10 | 114,61 ms | 126,31 ms | 151,26 ms | 78,62 MiB | 86,28 MiB | 11,08 MiB |
| 1.000.000 × 10 | 681,41 ms | 732,53 ms | 1,31 s | 658,09 MiB | 734,52 MiB | 11,28 MiB |

## Metodo e confini delle misure

- Release nativa su macOS arm64 e Apple M4 con 16,00 GiB di RAM. GlifiStore usa il limite predefinito di 8 partecipanti per batch parallelo. Un processo fresco per replica, database nuovo, esecuzione seriale del driver e ordine dei motori ruotato. Il file di ambiente identifica host, compilatore e binario.
- Stesse colonne intere non nulle, chiave intera crescente, INSERT costruiti dalla stessa stringa a blocchi di 32 righe e una transazione per la tabella. Il caricamento comprende la generazione dei parametri e le chiamate al motore. Ogni batch entra per intero in una singola chiamata SQL. Il riferimento prepara e finalizza le sue istruzioni a ogni chiamata. GlifiStore usa il percorso SQL e le impostazioni del motore del binario misurato.
- Il riferimento è la libreria **3.54.1** con WAL, synchronous FULL, fullfsync e checkpoint_fullfsync attivi. Le sue pagine misurano 4.096 byte e il checkpoint automatico è disabilitato. GlifiStore sincronizza il commit con il pager V3 e ritira il WAL durante lo stesso commit. La tabella separa l'analogo intervallo del riferimento in commit e checkpoint esplicito.
- Il tempo fino alla lettura somma per replica apertura e schema, caricamento, commit e l'eventuale checkpoint o consolidamento. Le tre configurazioni producono la stessa tabella logica. Il consolidamento V3 registra il prefisso necessario per ricostruire i dati colonnari alla riapertura. Il file mantiene pagine di righe.
- La prima query è la prima esecuzione del relativo caso su una connessione già caricata. Le successive usano la stessa connessione. Riapertura significa chiudere e aprire nuovamente il file nello stesso processo. Le letture di verifica successive alla riapertura sono misurate solo nel tempo complessivo del processo. La cache del filesystem resta affidata al sistema operativo.
- Il picco RSS è il massimo cumulativo dell'intero processo, comprese preparazione, query, rollback e riapertura. I campioni RSS delle fasi sono istantanei. Il valore misura la memoria residente del processo. La cache del filesystem non ripartita al processo richiede una misura separata. Le dimensioni del file sono lunghezze logiche e il WAL è misurato a stato pulito. KiB, MiB e GiB usano divisori binari.
- La prova riguarda chiavi e valori interi, una tabella e una sola transazione di caricamento. I risultati non qualificano latenza su workload concorrenti, commit puntuali ripetuti o comportamento in caso di perdita di alimentazione.

## Limite osservato

Il join su due intervalli derivati è escluso da tutte e tre le configurazioni per 1.000.000 × 30 e 1.000.000 × 10. A queste dimensioni un'esecuzione di controllo GlifiStore raggiunge il budget di lavoro della singola istruzione. Le altre cinque query sono state eseguite e verificate. [Log di ammissione](admission.log)

## UPDATE puntuale su file

Prova separata a due colonne intere con tre coppie per scala, nuove basi per ogni misura e ordine alternato. Usa V3 delta con un solo partecipante. Ogni esecuzione cambia il valore di una chiave e verifica tutte le righe dopo la riapertura. La preparazione misura BEGIN e UPDATE. Il caricamento iniziale e le verifiche restano fuori dal cronometro. Il riferimento misura il checkpoint esplicito separatamente. Il banco di prova esegue entrambe le configurazioni nello stesso processo e quindi non riporta picchi RSS per motore.

| Righe × colonne | Fase | V3 delta | Riferimento SQL |
| --- | --- | ---: | ---: |
| 10.000 × 2 | BEGIN e UPDATE | **23,79 µs** [9,12 µs–123,92 µs] | **15,62 µs** [9,88 µs–35,12 µs] |
| 10.000 × 2 | Commit | **20,89 ms** [20,83 ms–20,90 ms] | **7,93 ms** [2,51 ms–7,94 ms] |
| 10.000 × 2 | Checkpoint esplicito | — | **4,04 ms** [1,22 ms–8,16 ms] |
| 10.000 × 2 | Commit fino al ritiro del WAL | **20,89 ms** [20,83 ms–20,90 ms] | **11,97 ms** [3,73 ms–16,10 ms] |
| 100.000 × 2 | BEGIN e UPDATE | **35,67 µs** [23,58 µs–42,71 µs] | **12,00 µs** [8,92 µs–14,25 µs] |
| 100.000 × 2 | Commit | **50,89 ms** [50,86 ms–51,91 ms] | **7,93 ms** [7,92 ms–9,90 ms] |
| 100.000 × 2 | Checkpoint esplicito | — | **3,12 ms** [3,05 ms–15,05 ms] |
| 100.000 × 2 | Commit fino al ritiro del WAL | **50,89 ms** [50,86 ms–51,91 ms] | **11,05 ms** [10,98 ms–24,95 ms] |

[Osservazioni UPDATE](https://github.com/gipidevdor/GlifiStore/blob/9f53a2d284f6dd60db5d911b4b5f6c9a29647252/engineering/evidence/native-v3-reference-local-2026-12-12/point-updates.jsonl.gz)

## Risultati completi per configurazione

Il CSV include anche RSS e picco cumulativo a ogni fine fase, blocchi allocati dai file temporanei al termine della replica, tempo complessivo del processo e rapporti appaiati per replica. Nei rapporti riferimento/V3 o delta/consolidato, un valore sopra 1 indica un costo più basso al denominatore.

### 10.000 × 30

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **97,58 ms** [96,27 ms–116,29 ms] | **121,68 ms** [116,80 ms–126,50 ms] | **74,15 ms** [72,26 ms–74,20 ms] |
| Pronto per leggere | **76,95 ms** [74,89 ms–77,53 ms] | **97,22 ms** [92,44 ms–98,21 ms] | **52,44 ms** [51,06 ms–52,75 ms] |
| Commit fino al ritiro del WAL | **26,77 ms** [26,55 ms–27,46 ms] | **27,48 ms** [27,21 ms–30,81 ms] | **12,64 ms** [12,25 ms–14,18 ms] |
| Apertura e creazione schema | **24,98 ms** [23,84 ms–26,49 ms] | **25,04 ms** [24,33 ms–29,12 ms] | **9,01 ms** [8,83 ms–10,27 ms] |
| Caricamento nella transazione | **24,51 ms** [24,28 ms–24,51 ms] | **24,50 ms** [24,19 ms–24,81 ms] | **29,74 ms** [29,53 ms–29,80 ms] |
| Commit | **26,77 ms** [26,55 ms–27,46 ms] | **27,48 ms** [27,21 ms–30,81 ms] | **7,14 ms** [6,18 ms–7,47 ms] |
| Checkpoint esplicito | — | — | **6,07 ms** [5,17 ms–7,04 ms] |
| Consolidamento | — | **16,13 ms** [16,09 ms–18,16 ms] | — |
| Transazione, UPDATE puntuale e rollback | **7,50 µs** [7,04 µs–10,21 µs] | **3,15 ms** [3,08 ms–3,29 ms] | **17,50 µs** [16,62 µs–18,54 µs] |
| Chiusura e riapertura | **9,90 ms** [9,58 ms–13,32 ms] | **11,97 ms** [11,80 ms–14,90 ms] | **707,92 µs** [665,25 µs–746,21 µs] |
| COUNT(*), prima esecuzione | **39,50 µs** [31,92 µs–40,42 µs] | **41,08 µs** [38,75 µs–44,42 µs] | **32,75 µs** [26,67 µs–33,75 µs] |
| SUM con filtro, prima esecuzione | **146,92 µs** [102,00 µs–169,17 µs] | **25,12 µs** [23,17 µs–27,50 µs] | **340,83 µs** [333,00 µs–341,83 µs] |
| COUNT per gruppo, prima esecuzione | **56,12 µs** [50,29 µs–67,04 µs] | **24,21 µs** [23,88 µs–24,62 µs] | **1,38 ms** [1,37 ms–1,40 ms] |
| Ricerca per PK, prima esecuzione | **10,00 µs** [9,17 µs–10,00 µs] | **10,75 µs** [9,29 µs–11,12 µs] | **31,46 µs** [31,25 µs–37,88 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **94,88 µs** [94,79 µs–103,46 µs] | **91,50 µs** [87,33 µs–94,62 µs] | **166,38 µs** [150,79 µs–170,12 µs] |
| Join per uguaglianza di 16 chiavi, prima esecuzione | **50,96 µs** [48,96 µs–55,21 µs] | **60,92 µs** [59,00 µs–64,96 µs] | **37,71 µs** [36,50 µs–43,54 µs] |
| COUNT(*), a caldo | **542 ns** [500 ns–542 ns] | **625 ns** [500 ns–667 ns] | **12,21 µs** [12,00 µs–12,62 µs] |
| SUM con filtro, a caldo | **19,12 µs** [18,96 µs–19,25 µs] | **11,42 µs** [11,29 µs–11,42 µs] | **318,83 µs** [316,54 µs–321,21 µs] |
| COUNT per gruppo, a caldo | **31,83 µs** [31,54 µs–32,25 µs] | **8,00 µs** [7,96 µs–8,71 µs] | **1,30 ms** [1,28 ms–1,33 ms] |
| Ricerca per PK, a caldo | **1,67 µs** [1,58 µs–2,79 µs] | **1,46 µs** [1,29 µs–1,67 µs] | **21,29 µs** [19,71 µs–21,62 µs] |
| Intervallo ordinato di 128 righe, a caldo | **67,75 µs** [67,67 µs–67,96 µs] | **57,67 µs** [57,00 µs–60,83 µs] | **132,62 µs** [131,62 µs–135,71 µs] |
| Join per uguaglianza di 16 chiavi, a caldo | **15,46 µs** [15,21 µs–18,04 µs] | **14,21 µs** [13,58 µs–16,38 µs] | **17,58 µs** [15,71 µs–18,42 µs] |
| Picco RSS del processo | **18,70 MiB** [18,64 MiB–18,72 MiB] | **21,52 MiB** [21,50 MiB–21,53 MiB] | **8,30 MiB** [8,25 MiB–8,42 MiB] |
| RSS dopo la riapertura e le verifiche finali | **18,70 MiB** [18,64 MiB–18,72 MiB] | **21,52 MiB** [21,50 MiB–21,53 MiB] | **8,30 MiB** [8,25 MiB–8,42 MiB] |
| File principale | **3,78 MiB** [3,78 MiB–3,78 MiB] | **3,84 MiB** [3,84 MiB–3,84 MiB] | **916,00 KiB** [916,00 KiB–916,00 KiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

### 100.000 × 30

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **503,94 ms** [499,83 ms–522,24 ms] | **570,87 ms** [569,35 ms–573,68 ms] | **542,11 ms** [540,19 ms–549,71 ms] |
| Pronto per leggere | **390,97 ms** [379,91 ms–397,49 ms] | **416,88 ms** [415,91 ms–425,90 ms] | **363,93 ms** [362,18 ms–369,56 ms] |
| Commit fino al ritiro del WAL | **124,13 ms** [113,36 ms–127,92 ms] | **123,20 ms** [122,19 ms–130,72 ms] | **34,24 ms** [34,19 ms–36,27 ms] |
| Apertura e creazione schema | **25,82 ms** [25,08 ms–27,43 ms] | **25,91 ms** [24,16 ms–26,37 ms] | **9,40 ms** [8,33 ms–9,69 ms] |
| Caricamento nella transazione | **241,77 ms** [239,12 ms–243,75 ms] | **241,90 ms** [240,54 ms–244,05 ms] | **321,36 ms** [318,59 ms–323,61 ms] |
| Commit | **124,13 ms** [113,36 ms–127,92 ms] | **123,20 ms** [122,19 ms–130,72 ms] | **10,07 ms** [10,04 ms–10,12 ms] |
| Checkpoint esplicito | — | — | **24,15 ms** [24,11 ms–26,20 ms] |
| Consolidamento | — | **26,77 ms** [25,92 ms–26,97 ms] | — |
| Transazione, UPDATE puntuale e rollback | **11,83 µs** [8,50 µs–14,17 µs] | **22,94 ms** [22,92 ms–23,71 ms] | **23,00 µs** [20,75 µs–24,75 µs] |
| Chiusura e riapertura | **101,49 ms** [96,57 ms–104,62 ms] | **116,19 ms** [114,46 ms–117,88 ms] | **883,79 µs** [858,83 µs–897,17 µs] |
| COUNT(*), prima esecuzione | **40,00 µs** [32,12 µs–53,04 µs] | **29,50 µs** [27,96 µs–31,71 µs] | **2,53 ms** [2,51 ms–2,54 ms] |
| SUM con filtro, prima esecuzione | **633,04 µs** [368,38 µs–1,06 ms] | **42,46 µs** [40,92 µs–58,33 µs] | **5,29 ms** [5,28 ms–5,31 ms] |
| COUNT per gruppo, prima esecuzione | **835,83 µs** [758,54 µs–1,16 ms] | **71,00 µs** [68,79 µs–72,21 µs] | **20,52 ms** [20,40 ms–20,58 ms] |
| Ricerca per PK, prima esecuzione | **16,88 µs** [14,42 µs–18,00 µs] | **7,96 µs** [6,54 µs–8,00 µs] | **50,58 µs** [49,96 µs–56,42 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **99,00 µs** [92,38 µs–107,00 µs] | **79,83 µs** [78,92 µs–79,96 µs] | **167,38 µs** [165,71 µs–170,42 µs] |
| Join per uguaglianza di 16 chiavi, prima esecuzione | **50,08 µs** [45,21 µs–57,79 µs] | **44,08 µs** [40,08 µs–48,67 µs] | **40,12 µs** [38,88 µs–41,25 µs] |
| COUNT(*), a caldo | **500 ns** [458 ns–500 ns] | **500 ns** [458 ns–500 ns] | **1,97 ms** [1,95 ms–1,98 ms] |
| SUM con filtro, a caldo | **138,62 µs** [115,12 µs–192,29 µs] | **10,38 µs** [10,12 µs–18,62 µs] | **5,30 ms** [5,30 ms–5,31 ms] |
| COUNT per gruppo, a caldo | **491,08 µs** [433,00 µs–591,08 µs] | **58,25 µs** [58,25 µs–59,62 µs] | **19,96 ms** [19,74 ms–20,26 ms] |
| Ricerca per PK, a caldo | **1,71 µs** [1,42 µs–1,79 µs] | **1,46 µs** [1,46 µs–2,92 µs] | **20,25 µs** [19,75 µs–21,50 µs] |
| Intervallo ordinato di 128 righe, a caldo | **68,17 µs** [67,67 µs–68,38 µs] | **57,79 µs** [57,79 µs–59,46 µs] | **134,46 µs** [133,75 µs–135,42 µs] |
| Join per uguaglianza di 16 chiavi, a caldo | **15,17 µs** [15,12 µs–15,17 µs] | **14,83 µs** [13,29 µs–15,71 µs] | **17,04 µs** [16,83 µs–17,12 µs] |
| Picco RSS del processo | **144,23 MiB** [144,23 MiB–144,31 MiB] | **167,19 MiB** [167,19 MiB–167,22 MiB] | **11,25 MiB** [11,22 MiB–11,33 MiB] |
| RSS dopo la riapertura e le verifiche finali | **144,20 MiB** [144,19 MiB–144,30 MiB] | **144,66 MiB** [144,59 MiB–144,69 MiB] | **11,25 MiB** [11,22 MiB–11,33 MiB] |
| File principale | **35,67 MiB** [35,67 MiB–35,67 MiB] | **35,73 MiB** [35,73 MiB–35,73 MiB] | **8,97 MiB** [8,97 MiB–8,97 MiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

### 300.000 × 30

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **1,45 s** [1,42 s–1,45 s] | **1,57 s** [1,56 s–1,59 s] | **1,58 s** [1,58 s–1,58 s] |
| Pronto per leggere | **1,06 s** [1,05 s–1,10 s] | **1,11 s** [1,10 s–1,12 s] | **1,04 s** [1,04 s–1,04 s] |
| Commit fino al ritiro del WAL | **308,21 ms** [291,90 ms–314,03 ms] | **312,51 ms** [312,22 ms–316,57 ms] | **47,98 ms** [47,92 ms–48,32 ms] |
| Apertura e creazione schema | **25,25 ms** [23,93 ms–27,93 ms] | **25,42 ms** [25,24 ms–27,08 ms] | **10,11 ms** [8,31 ms–10,82 ms] |
| Caricamento nella transazione | **734,43 ms** [725,24 ms–764,18 ms] | **718,39 ms** [715,66 ms–725,45 ms] | **983,37 ms** [979,04 ms–983,49 ms] |
| Commit | **308,21 ms** [291,90 ms–314,03 ms] | **312,51 ms** [312,22 ms–316,57 ms] | **10,52 ms** [9,92 ms–10,57 ms] |
| Checkpoint esplicito | — | — | **37,41 ms** [37,41 ms–38,41 ms] |
| Consolidamento | — | **51,93 ms** [48,84 ms–53,46 ms] | — |
| Transazione, UPDATE puntuale e rollback | **15,04 µs** [10,25 µs–18,58 µs] | **82,42 ms** [81,93 ms–91,18 ms] | **23,54 µs** [20,71 µs–23,58 µs] |
| Chiusura e riapertura | **314,00 ms** [289,79 ms–316,37 ms] | **358,27 ms** [356,88 ms–368,05 ms] | **1,01 ms** [952,21 µs–1,02 ms] |
| COUNT(*), prima esecuzione | **53,12 µs** [38,04 µs–53,25 µs] | **35,33 µs** [32,79 µs–37,00 µs] | **7,42 ms** [7,36 ms–7,56 ms] |
| SUM con filtro, prima esecuzione | **2,01 ms** [1,17 ms–2,04 ms] | **115,42 µs** [111,92 µs–124,25 µs] | **17,52 ms** [17,47 ms–17,57 ms] |
| COUNT per gruppo, prima esecuzione | **6,16 ms** [4,70 ms–6,84 ms] | **222,29 µs** [184,79 µs–267,58 µs] | **63,12 ms** [63,02 ms–63,45 ms] |
| Ricerca per PK, prima esecuzione | **34,00 µs** [28,75 µs–36,17 µs] | **16,04 µs** [14,21 µs–17,38 µs] | **74,83 µs** [66,21 µs–76,46 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **125,54 µs** [103,33 µs–226,92 µs] | **84,50 µs** [82,38 µs–87,46 µs] | **187,46 µs** [165,67 µs–225,17 µs] |
| Join per uguaglianza di 16 chiavi, prima esecuzione | **63,54 µs** [60,71 µs–64,17 µs] | **45,92 µs** [43,83 µs–46,42 µs] | **38,21 µs** [37,54 µs–39,92 µs] |
| COUNT(*), a caldo | **541 ns** [500 ns–583 ns] | **541 ns** [500 ns–542 ns] | **6,82 ms** [6,76 ms–6,82 ms] |
| SUM con filtro, a caldo | **1,03 ms** [625,88 µs–1,10 ms] | **28,88 µs** [27,58 µs–29,62 µs] | **17,25 ms** [16,94 ms–17,40 ms] |
| COUNT per gruppo, a caldo | **6,42 ms** [4,53 ms–6,84 ms] | **170,67 µs** [170,12 µs–171,38 µs] | **62,09 ms** [61,80 ms–62,48 ms] |
| Ricerca per PK, a caldo | **1,46 µs** [1,46 µs–1,75 µs] | **1,75 µs** [1,46 µs–1,92 µs] | **20,21 µs** [19,79 µs–20,33 µs] |
| Intervallo ordinato di 128 righe, a caldo | **69,33 µs** [67,79 µs–76,08 µs] | **59,50 µs** [59,00 µs–60,75 µs] | **134,83 µs** [131,79 µs–138,08 µs] |
| Join per uguaglianza di 16 chiavi, a caldo | **14,12 µs** [13,58 µs–17,17 µs] | **14,08 µs** [13,58 µs–14,29 µs] | **15,00 µs** [14,88 µs–16,25 µs] |
| Picco RSS del processo | **353,58 MiB** [353,58 MiB–353,61 MiB] | **422,47 MiB** [422,47 MiB–422,48 MiB] | **11,39 MiB** [11,30 MiB–11,44 MiB] |
| RSS dopo la riapertura e le verifiche finali | **353,58 MiB** [353,58 MiB–353,59 MiB] | **351,12 MiB** [351,06 MiB–351,14 MiB] | **11,39 MiB** [11,30 MiB–11,44 MiB] |
| File principale | **106,64 MiB** [106,64 MiB–106,64 MiB] | **106,70 MiB** [106,70 MiB–106,70 MiB] | **26,91 MiB** [26,91 MiB–26,91 MiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

### 1.000.000 × 30

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **4,67 s** [4,61 s–4,93 s] | **4,94 s** [4,94 s–4,99 s] | **5,18 s** [5,17 s–5,21 s] |
| Pronto per leggere | **3,40 s** [3,36 s–3,42 s] | **3,52 s** [3,50 s–3,55 s] | **3,36 s** [3,36 s–3,39 s] |
| Commit fino al ritiro del WAL | **928,40 ms** [903,28 ms–933,68 ms] | **923,05 ms** [907,32 ms–926,15 ms] | **125,59 ms** [119,85 ms–126,15 ms] |
| Apertura e creazione schema | **26,59 ms** [25,90 ms–27,56 ms] | **29,39 ms** [26,40 ms–29,50 ms] | **10,87 ms** [10,75 ms–12,24 ms] |
| Caricamento nella transazione | **2,45 s** [2,43 s–2,46 s] | **2,45 s** [2,42 s–2,46 s] | **3,23 s** [3,22 s–3,25 s] |
| Commit | **928,40 ms** [903,28 ms–933,68 ms] | **923,05 ms** [907,32 ms–926,15 ms] | **11,64 ms** [8,26 ms–12,14 ms] |
| Checkpoint esplicito | — | — | **113,45 ms** [111,59 ms–114,50 ms] |
| Consolidamento | — | **136,00 ms** [129,17 ms–138,15 ms] | — |
| Transazione, UPDATE puntuale e rollback | **25,62 µs** [22,71 µs–26,21 µs] | **264,88 ms** [240,31 ms–272,33 ms] | **24,96 µs** [19,42 µs–26,62 µs] |
| Chiusura e riapertura | **1,04 s** [1,04 s–1,06 s] | **1,14 s** [1,14 s–1,14 s] | **1,10 ms** [1,02 ms–1,13 ms] |
| COUNT(*), prima esecuzione | **67,88 µs** [61,12 µs–227,62 µs] | **38,54 µs** [36,88 µs–39,33 µs] | **24,77 ms** [24,61 ms–25,04 ms] |
| SUM con filtro, prima esecuzione | **4,86 ms** [4,84 ms–4,89 ms] | **270,67 µs** [248,79 µs–286,54 µs] | **60,44 ms** [58,72 ms–60,94 ms] |
| COUNT per gruppo, prima esecuzione | **23,14 ms** [21,98 ms–24,12 ms] | **764,92 µs** [740,33 µs–792,58 µs] | **213,40 ms** [210,37 ms–213,57 ms] |
| Ricerca per PK, prima esecuzione | **23,21 µs** [18,58 µs–33,75 µs] | **27,92 µs** [27,62 µs–32,75 µs] | **86,04 µs** [74,04 µs–86,62 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **138,00 µs** [110,92 µs–146,46 µs] | **86,38 µs** [85,38 µs–90,83 µs] | **173,25 µs** [165,83 µs–173,83 µs] |
| COUNT(*), a caldo | **500 ns** [500 ns–542 ns] | **541 ns** [500 ns–583 ns] | **24,11 ms** [23,88 ms–24,23 ms] |
| SUM con filtro, a caldo | **4,14 ms** [4,12 ms–4,18 ms] | **82,75 µs** [79,75 µs–98,71 µs] | **60,31 ms** [59,08 ms–60,38 ms] |
| COUNT per gruppo, a caldo | **24,40 ms** [24,36 ms–25,26 ms] | **569,21 µs** [564,58 µs–572,58 µs] | **213,12 ms** [211,59 ms–214,25 ms] |
| Ricerca per PK, a caldo | **2,25 µs** [1,50 µs–4,88 µs] | **1,54 µs** [1,46 µs–3,79 µs] | **21,04 µs** [20,33 µs–21,96 µs] |
| Intervallo ordinato di 128 righe, a caldo | **66,42 µs** [65,88 µs–68,25 µs] | **60,83 µs** [60,33 µs–63,25 µs] | **133,17 µs** [131,42 µs–134,88 µs] |
| Picco RSS del processo | **1,22 GiB** [1,22 GiB–1,22 GiB] | **1,44 GiB** [1,44 GiB–1,44 GiB] | **11,56 MiB** [11,50 MiB–11,64 MiB] |
| RSS dopo la riapertura e le verifiche finali | **1,22 GiB** [1,22 GiB–1,22 GiB] | **1,20 GiB** [1,20 GiB–1,20 GiB] | **11,44 MiB** [11,38 MiB–11,50 MiB] |
| File principale | **354,98 MiB** [354,98 MiB–354,98 MiB] | **355,05 MiB** [355,05 MiB–355,05 MiB] | **89,72 MiB** [89,72 MiB–89,72 MiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

### 100.000 × 10

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **174,98 ms** [168,56 ms–187,27 ms] | **198,34 ms** [196,80 ms–205,14 ms] | **300,96 ms** [300,09 ms–301,15 ms] |
| Pronto per leggere | **114,61 ms** [108,53 ms–127,21 ms] | **126,31 ms** [125,58 ms–129,01 ms] | **151,26 ms** [150,63 ms–151,88 ms] |
| Commit fino al ritiro del WAL | **74,51 ms** [72,77 ms–80,42 ms] | **73,76 ms** [72,91 ms–74,60 ms] | **22,08 ms** [21,58 ms–23,94 ms] |
| Apertura e creazione schema | **26,61 ms** [26,51 ms–47,20 ms] | **25,92 ms** [24,63 ms–27,31 ms] | **12,38 ms** [9,26 ms–12,53 ms] |
| Caricamento nella transazione | **7,51 ms** [7,24 ms–7,58 ms] | **7,30 ms** [7,12 ms–7,39 ms] | **117,42 ms** [116,53 ms–118,05 ms] |
| Commit | **74,51 ms** [72,77 ms–80,42 ms] | **73,76 ms** [72,91 ms–74,60 ms] | **10,05 ms** [9,50 ms–11,87 ms] |
| Checkpoint esplicito | — | — | **12,07 ms** [12,03 ms–12,08 ms] |
| Consolidamento | — | **19,69 ms** [19,63 ms–20,64 ms] | — |
| Transazione, UPDATE puntuale e rollback | **13,62 µs** [11,29 µs–15,62 µs] | **13,28 ms** [13,27 ms–13,61 ms] | **19,83 µs** [16,83 µs–19,96 µs] |
| Chiusura e riapertura | **46,11 ms** [45,98 ms–46,34 ms] | **46,20 ms** [45,82 ms–46,94 ms] | **842,92 µs** [773,54 µs–862,25 µs] |
| COUNT(*), prima esecuzione | **52,29 µs** [50,50 µs–55,29 µs] | **49,50 µs** [49,50 µs–282,42 µs] | **859,04 µs** [855,67 µs–864,38 µs] |
| SUM con filtro, prima esecuzione | **609,25 µs** [596,71 µs–644,17 µs] | **67,88 µs** [56,25 µs–140,42 µs] | **3,85 ms** [3,79 ms–3,88 ms] |
| COUNT per gruppo, prima esecuzione | **253,67 µs** [241,88 µs–258,46 µs] | **74,38 µs** [74,38 µs–124,75 µs] | **18,52 ms** [18,47 ms–20,35 ms] |
| Ricerca per PK, prima esecuzione | **11,25 µs** [10,58 µs–40,54 µs] | **6,54 µs** [6,38 µs–7,29 µs] | **17,38 µs** [16,12 µs–20,46 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **49,79 µs** [47,17 µs–54,75 µs] | **48,12 µs** [42,38 µs–75,00 µs] | **67,46 µs** [65,33 µs–70,75 µs] |
| Join per uguaglianza di 16 chiavi, prima esecuzione | **59,96 µs** [58,79 µs–64,21 µs] | **53,21 µs** [52,50 µs–70,71 µs] | **37,67 µs** [37,42 µs–37,79 µs] |
| COUNT(*), a caldo | **583 ns** [500 ns–583 ns] | **583 ns** [541 ns–584 ns] | **674,58 µs** [674,33 µs–678,17 µs] |
| SUM con filtro, a caldo | **79,25 µs** [73,92 µs–92,21 µs] | **11,12 µs** [10,46 µs–28,96 µs] | **3,81 ms** [3,77 ms–3,82 ms] |
| COUNT per gruppo, a caldo | **221,17 µs** [216,71 µs–230,62 µs] | **58,83 µs** [58,33 µs–59,54 µs] | **18,15 ms** [18,05 ms–18,20 ms] |
| Ricerca per PK, a caldo | **1,08 µs** [958 ns–1,17 µs] | **3,08 µs** [1,00 µs–3,21 µs] | **6,62 µs** [6,33 µs–8,92 µs] |
| Intervallo ordinato di 128 righe, a caldo | **30,67 µs** [28,33 µs–31,83 µs] | **24,79 µs** [23,12 µs–26,62 µs] | **52,21 µs** [52,12 µs–54,25 µs] |
| Join per uguaglianza di 16 chiavi, a caldo | **20,83 µs** [20,08 µs–21,21 µs] | **18,00 µs** [16,58 µs–19,92 µs] | **17,04 µs** [16,71 µs–19,54 µs] |
| Picco RSS del processo | **78,62 MiB** [78,59 MiB–78,64 MiB] | **86,28 MiB** [86,28 MiB–86,28 MiB] | **11,08 MiB** [11,02 MiB–11,12 MiB] |
| RSS dopo la riapertura e le verifiche finali | **78,59 MiB** [78,58 MiB–78,61 MiB] | **77,77 MiB** [77,77 MiB–77,80 MiB] | **11,08 MiB** [11,02 MiB–11,12 MiB] |
| File principale | **18,06 MiB** [18,06 MiB–18,06 MiB] | **18,12 MiB** [18,12 MiB–18,12 MiB] | **3,20 MiB** [3,20 MiB–3,20 MiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

### 1.000.000 × 10

| Operazione | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Processo completo | **1,20 s** [1,19 s–1,22 s] | **1,30 s** [1,27 s–1,30 s] | **2,82 s** [2,80 s–2,84 s] |
| Pronto per leggere | **681,41 ms** [681,29 ms–704,03 ms] | **732,53 ms** [720,11 ms–741,01 ms] | **1,31 s** [1,30 s–1,32 s] |
| Commit fino al ritiro del WAL | **587,05 ms** [583,83 ms–607,09 ms] | **587,76 ms** [581,50 ms–595,54 ms] | **58,36 ms** [56,22 ms–59,22 ms] |
| Apertura e creazione schema | **25,65 ms** [25,29 ms–25,98 ms] | **26,34 ms** [26,16 ms–28,36 ms] | **9,40 ms** [7,59 ms–9,85 ms] |
| Caricamento nella transazione | **71,29 ms** [68,96 ms–71,59 ms] | **71,19 ms** [70,25 ms–71,24 ms] | **1,24 s** [1,24 s–1,25 s] |
| Commit | **587,05 ms** [583,83 ms–607,09 ms] | **587,76 ms** [581,50 ms–595,54 ms] | **9,87 ms** [7,13 ms–9,91 ms] |
| Checkpoint esplicito | — | — | **49,09 ms** [48,45 ms–49,35 ms] |
| Consolidamento | — | **45,18 ms** [42,20 ms–47,95 ms] | — |
| Transazione, UPDATE puntuale e rollback | **25,50 µs** [16,62 µs–25,50 µs] | **82,22 ms** [82,09 ms–83,55 ms] | **23,75 µs** [23,33 µs–25,50 µs] |
| Chiusura e riapertura | **460,35 ms** [448,91 ms–462,39 ms] | **454,62 ms** [439,37 ms–457,01 ms] | **1,04 ms** [1,01 ms–1,10 ms] |
| COUNT(*), prima esecuzione | **61,33 µs** [58,42 µs–61,46 µs] | **38,71 µs** [37,29 µs–39,08 µs] | **8,69 ms** [8,68 ms–8,89 ms] |
| SUM con filtro, prima esecuzione | **2,57 ms** [2,56 ms–2,58 ms] | **258,46 µs** [251,33 µs–309,42 µs] | **40,60 ms** [40,36 ms–40,84 ms] |
| COUNT per gruppo, prima esecuzione | **3,79 ms** [3,63 ms–4,22 ms] | **669,71 µs** [665,38 µs–671,96 µs] | **200,12 ms** [195,74 ms–200,86 ms] |
| Ricerca per PK, prima esecuzione | **13,54 µs** [11,04 µs–14,96 µs] | **11,50 µs** [10,46 µs–12,04 µs] | **47,75 µs** [44,33 µs–53,25 µs] |
| Intervallo ordinato di 128 righe, prima esecuzione | **54,17 µs** [52,29 µs–68,12 µs] | **46,04 µs** [45,21 µs–48,67 µs] | **74,79 µs** [74,42 µs–75,88 µs] |
| COUNT(*), a caldo | **542 ns** [542 ns–542 ns] | **542 ns** [500 ns–583 ns] | **8,15 ms** [8,07 ms–8,26 ms] |
| SUM con filtro, a caldo | **1,63 ms** [1,60 ms–1,68 ms] | **80,67 µs** [74,00 µs–90,50 µs] | **40,52 ms** [39,71 ms–40,76 ms] |
| COUNT per gruppo, a caldo | **3,68 ms** [3,61 ms–4,03 ms] | **580,92 µs** [580,33 µs–585,04 µs] | **200,31 ms** [198,06 ms–201,78 ms] |
| Ricerca per PK, a caldo | **1,00 µs** [1,00 µs–1,04 µs] | **1,17 µs** [917 ns–2,92 µs] | **7,50 µs** [6,38 µs–8,75 µs] |
| Intervallo ordinato di 128 righe, a caldo | **30,42 µs** [29,79 µs–30,67 µs] | **24,83 µs** [23,54 µs–25,21 µs] | **53,46 µs** [53,25 µs–55,17 µs] |
| Picco RSS del processo | **658,09 MiB** [658,09 MiB–658,11 MiB] | **734,52 MiB** [734,48 MiB–734,56 MiB] | **11,28 MiB** [11,23 MiB–11,31 MiB] |
| RSS dopo la riapertura e le verifiche finali | **658,06 MiB** [658,05 MiB–658,06 MiB] | **643,58 MiB** [643,58 MiB–643,62 MiB] | **11,28 MiB** [11,23 MiB–11,31 MiB] |
| File principale | **178,86 MiB** [178,86 MiB–178,86 MiB] | **178,92 MiB** [178,92 MiB–178,92 MiB] | **31,99 MiB** [31,99 MiB–31,99 MiB] |
| WAL a stato pulito | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] | **0 B** [0 B–0 B] |

## Dati e riproduzione

[Osservazioni native](https://github.com/gipidevdor/GlifiStore/blob/9f53a2d284f6dd60db5d911b4b5f6c9a29647252/engineering/evidence/native-v3-reference-local-2026-12-12/raw.jsonl.gz) · [Statistiche complete](https://github.com/gipidevdor/GlifiStore/blob/9f53a2d284f6dd60db5d911b4b5f6c9a29647252/engineering/evidence/native-v3-reference-local-2026-12-12/summary.csv) · [Ambiente e provenienza](environment.json)

[Comandi](commands.txt) · [Configurazione della build](build-configuration.txt) · [Test della comparazione](comparison-tests.log)

[Hash dei sorgenti](SOURCE_SHA256SUMS) · [Hash degli input dei binari](BINARY_INPUT_SHA256SUMS) · [Hash dei risultati](SHA256SUMS)

Il generatore verifica il numero di righe, i digest deterministici attesi e la rotazione del disegno sperimentale prima di pubblicare le statistiche. Per rigenerare il rapporto, eseguire il comando nella cartella della campagna in un checkout del [commit di archivio](https://github.com/gipidevdor/GlifiStore/tree/9f53a2d284f6dd60db5d911b4b5f6c9a29647252).

```sh
python3 report.py
```
