# GlifiStore V3 e motore SQL di riferimento

Release nativa su Apple M4 arm64. macOS 27.2.1 26B131. Libreria di riferimento `3.54.1`.
Scala con **72/72 processi riusciti**, 8 forme misurate e fino a 1.000.000 righe × 30 colonne nella sezione principale.

[Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/raw.jsonl.gz) · [Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/summary.csv) · [Ambiente](environment.json)

## 1.000.000 × 30 · File durevole · Tabella singola

Ogni cella indica **mediana** [minimo–massimo] delle repliche indipendenti. Il trattino indica misura assente.

### Preparazione, durata e risorse

| Misura | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| Apertura e schema | **26,87 ms** [24,58 ms–33,88 ms] | **34,43 ms** [29,54 ms–35,59 ms] | **10,68 ms** [9,92 ms–13,76 ms] |
| Caricamento in transazione | **4,21 s** [4,21 s–4,23 s] | **4,23 s** [4,21 s–4,25 s] | **3,22 s** [3,22 s–3,22 s] |
| Commit fino al ritiro del WAL | **1,89 s** [1,85 s–1,89 s] | **1,87 s** [1,79 s–1,91 s] | **129,57 ms** [128,75 ms–133,05 ms] |
| Checkpoint esplicito | — | — | **118,92 ms** [118,62 ms–121,70 ms] |
| Consolidamento | — | **4,26 s** [4,08 s–4,36 s] | — |
| Somma delle fasi fino alla lettura | **6,11 s** [6,09 s–6,15 s] | **10,31 s** [10,23 s–10,52 s] | **3,36 s** [3,36 s–3,37 s] |
| UPDATE e rollback | **1,81 s** [1,79 s–1,82 s] | **1,84 s** [1,84 s–1,86 s] | **23,08 µs** [22,58 µs–23,46 µs] |
| Chiusura e riapertura | **9,82 ms** [8,28 ms–12,00 ms] | **8,54 ms** [6,73 ms–9,75 ms] | **1,08 ms** [994,04 µs–1,27 ms] |
| Picco RSS del processo | **16,27 MiB** [16,23 MiB–16,39 MiB] | **19,14 MiB** [19,11 MiB–19,17 MiB] | **11,69 MiB** [11,62 MiB–11,73 MiB] |
| RSS istantaneo alla riapertura | **12,28 MiB** [12,25 MiB–16,39 MiB] | **15,19 MiB** [15,17 MiB–19,11 MiB] | **11,56 MiB** [11,45 MiB–11,59 MiB] |
| Lunghezza logica del file dati | **354,98 MiB** [354,98 MiB–354,98 MiB] | **743,92 MiB** [743,92 MiB–743,92 MiB] | **89,72 MiB** [89,72 MiB–89,72 MiB] |
| Blocchi allocati nello scratch | **368,05 MiB** [368,05 MiB–368,05 MiB] | **752,05 MiB** [752,05 MiB–752,05 MiB] | **96,06 MiB** [96,06 MiB–96,06 MiB] |

### Prima chiamata dopo la preparazione

| Misura | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| COUNT(*) | **67,56 ms** [62,60 ms–70,10 ms] | **63,81 ms** [63,19 ms–63,90 ms] | **24,51 ms** [24,21 ms–24,82 ms] |
| SUM filtrato | **1,33 s** [1,33 s–1,40 s] | **313,74 ms** [311,52 ms–338,78 ms] | **59,96 ms** [55,97 ms–60,09 ms] |
| COUNT per gruppo | **861,33 ms** [837,84 ms–870,16 ms] | **330,84 ms** [321,38 ms–342,81 ms] | **212,19 ms** [211,69 ms–213,72 ms] |
| Lookup per chiave primaria | **167,42 µs** [127,92 µs–174,83 µs] | **490,00 µs** [473,58 µs–493,62 µs] | **87,12 µs** [75,12 µs–92,25 µs] |
| Intervallo ordinato di 128 righe | **662,53 ms** [662,32 ms–694,27 ms] | **751,24 ms** [730,55 ms–754,14 ms] | **172,29 µs** [169,88 µs–172,58 µs] |
| Self-join su 16 chiavi | **469,29 ms** [467,51 ms–471,80 ms] | **334,78 ms** [333,26 ms–340,88 ms] | **37,92 µs** [37,25 µs–40,46 µs] |

### Chiamate successive

| Misura | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| COUNT(*) | **62,99 ms** [61,41 ms–66,07 ms] | **60,22 ms** [58,95 ms–62,43 ms] | **23,68 ms** [23,65 ms–24,38 ms] |
| SUM filtrato | **1,37 s** [1,35 s–1,41 s] | **336,21 ms** [312,98 ms–339,21 ms] | **59,96 ms** [59,54 ms–60,19 ms] |
| COUNT per gruppo | **867,94 ms** [847,67 ms–873,53 ms] | **330,83 ms** [317,98 ms–343,33 ms] | **212,61 ms** [210,52 ms–215,58 ms] |
| Lookup per chiave primaria | **73,00 µs** [71,88 µs–74,75 µs] | **263,54 µs** [261,17 µs–265,71 µs] | **21,08 µs** [21,04 µs–21,50 µs] |
| Intervallo ordinato di 128 righe | **681,98 ms** [675,68 ms–693,60 ms] | **746,99 ms** [730,66 ms–751,13 ms] | **132,42 µs** [130,46 µs–134,08 µs] |
| Self-join su 16 chiavi | **46,21 µs** [44,50 µs–46,62 µs] | **44,92 µs** [43,92 µs–45,50 µs] | **16,71 µs** [16,62 µs–17,04 µs] |

### Rapporti per replica

Ogni rapporto divide la misura del primo profilo per quella del secondo nella stessa replica. Ad esempio, `Riferimento / consolidato = 2×` significa che il riferimento ha richiesto il doppio del tempo o della memoria. I valori mostrati sono mediane dei rapporti.

| Misura | Riferimento / delta | Riferimento / consolidato | Delta / consolidato |
| --- | ---: | ---: | ---: |
| SUM filtrato a caldo | 0,044× | 0,18× | 4,09× |
| COUNT per gruppo a caldo | 0,25× | 0,65× | 2,64× |
| Intervallo ordinato di 128 righe a caldo | 0,00019× | 0,00018× | 0,91× |
| Commit e ritiro WAL | 0,070× | 0,069× | 1,01× |
| Picco RSS processo | 0,72× | 0,61× | 0,85× |

- L’intervallo ordinato da 128 righe a caldo richiede **681,98 ms / 746,99 ms / 132,42 µs** nell’ordine delta, consolidato e riferimento. Il lookup di uguaglianza e il self-join sui due intervalli ristretti usano carichi distinti.
- Il self-join sui due intervalli da 16 chiavi misura **469,29 ms / 334,78 ms / 37,92 µs** alla prima chiamata e **46,21 µs / 44,92 µs / 16,71 µs** a caldo, nello stesso ordine.
- BEGIN, UPDATE puntuale e rollback insieme richiedono **1,81 s / 1,84 s / 23,08 µs** nello stesso ordine. La misura comprende l’esecuzione della modifica oltre all’annullamento.
- Il consolidamento costa **4,26 s** e riduce la mediana del SUM filtrato a caldo di **1,04 s** su questa fixture.
- A parità di righe, la lunghezza logica V3 del file passa da **354,98 MiB** in delta a **743,92 MiB** dopo il consolidamento. La reclamazione delle pagine resta fuori da questa prova.

## Controllo in memoria · 100.000 × 30

### Aggregazioni e memoria residente

| Misura | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| SUM filtrato a caldo | **162,54 µs** [113,83 µs–221,92 µs] | **11,21 µs** [10,42 µs–14,17 µs] | **3,23 ms** [3,22 ms–3,30 ms] |
| COUNT per gruppo a caldo | **584,17 µs** [469,92 µs–599,33 µs] | **58,79 µs** [58,71 µs–59,00 µs] | **17,30 ms** [17,24 ms–17,42 ms] |
| Picco RSS processo | **32,34 MiB** [32,33 MiB–32,34 MiB] | **54,39 MiB** [54,33 MiB–54,39 MiB] | **20,50 MiB** [20,48 MiB–20,53 MiB] |


## UPDATE puntuale con commit durevole

Controllo a parte con una sola riga modificata e due colonne. Il totale somma, per campione, BEGIN, UPDATE e commit fino al ritiro del WAL.

| Righe × colonne | V3 | Riferimento SQL |
| --- | ---: | ---: |
| 10.000 × 2 | **25,00 ms** [22,94 ms–25,69 ms] | **11,92 ms** [11,88 ms–12,00 ms] |
| 100.000 × 2 | **70,21 ms** [68,31 ms–71,20 ms] | **11,97 ms** [11,84 ms–12,09 ms] |

[Campioni UPDATE](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/point-updates.jsonl.gz)

## Ordinamento senza indice · 30 colonne

Controllo su file con `ORDER BY score DESC, id ASC`, offset 13, 16 righe materializzate e un partecipante V3. Tre processi per profilo dopo la preparazione in processi separati. Il picco RSS include apertura e tre query. La mediana a caldo comprende sei chiamate per profilo.

| Righe | Profilo | Prima chiamata | A caldo | Picco RSS |
| ---: | --- | ---: | ---: | ---: |
| 10.000 | V3 delta | 56,69 ms | 56,42 ms | 7,03 MiB |
| 10.000 | V3 consolidato | 58,36 ms | 57,90 ms | 7,69 MiB |
| 10.000 | Riferimento SQL | 1,17 ms | 661,17 µs | 7,42 MiB |
| 100.000 | V3 delta | 625,67 ms | 623,26 ms | 6,91 MiB |
| 100.000 | V3 consolidato | 630,77 ms | 630,22 ms | 7,55 MiB |
| 100.000 | Riferimento SQL | 9,72 ms | 8,90 ms | 8,66 MiB |

[Campioni ordinamento](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/order_raw.jsonl) · [Mediane ordinamento](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/order_summary.json)

## Andamento alla scala maggiore

[Mediane per query a caldo a larghezza massima](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/latenza.png)

[Picco di processo e RSS alla riapertura](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/memoria.png)

I grafici riportano mediane per la tabella singola su file alla larghezza massima, con assi logaritmici. La matrice CSV contiene le altre larghezze, il controllo in memoria e le misure fase per fase.

## Matrice e ammissione

| Forma | V3 delta | V3 consolidato | Riferimento SQL |
| --- | ---: | ---: | ---: |
| 1.000 × 30 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 10.000 × 30 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 100.000 × 10 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 100.000 × 30 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 300.000 × 30 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 1.000.000 × 10 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 1.000.000 × 30 · File durevole · Tabella singola | 3/3 | 3/3 | 3/3 |
| 100.000 × 30 · Memoria · Tabella singola | 3/3 | 3/3 | 3/3 |

Le quote V3 della fixture sono 1.000.000 righe per relazione e 30.000.000 celle per catalogo.
Controlli separati di capacità riusciti per V3 delta, V3 consolidato. La riga successiva alla milionesima è rifiutata, il conteggio commesso resta 1.000.000 e il risultato puntuale è verificato dopo riapertura. I controlli usano un sottoinsieme di query e restano fuori dai tempi comparativi.

## Perimetro e riproduzione

- Ogni processo usa dati interi deterministici, chiave `INTEGER PRIMARY KEY NOT NULL` e un database nuovo. Le tre configurazioni ruotano nell’ordine dei processi. Ogni query confronta riga, ordine e valori con l’oracolo. Le letture materializzano gli stessi risultati. Il riferimento prepara SQL a ogni chiamata. GlifiStore usa le proprie cache secondo il percorso predefinito, con fino a 8 partecipanti. Apertura include la creazione dello schema e caricamento include BEGIN e le INSERT parametrizzate.
- La prima esecuzione segue la preparazione del database. A caldo, ogni replica contribuisce con la mediana delle cinque letture successive. La riapertura è logica e usa la cache filesystem del sistema.
- Il profilo su file legge `WAL`, `synchronous=FULL`, `fullfsync=ON`, `checkpoint_fullfsync=ON` e checkpoint automatico disabilitato dal riferimento. Somma COMMIT e checkpoint `TRUNCATE`. V3 completa il ritiro del WAL nel suo intervallo COMMIT. La prova misura questi confini software.
- Il picco RSS è cumulativo per l’intero processo. L’RSS di fase è istantaneo, con owner aperti. La lunghezza logica del file dati e i blocchi fisici allocati nello scratch sono misure separate. Le impronte dipendono anche dalla codifica su disco, dalla chiave intera e dal dominio dei valori.
- Il self-join usa due intervalli da 16 chiavi. La pagina ordinata da 128 righe è un altro carico e segue il proprio percorso. Le due serie misurano effetti distinti della crescita della tabella.
- Il confronto riguarda un processo alla volta e la fixture BIGINT specificata. Concorrenza tra client, cache a freddo e perdita fisica di alimentazione richiedono campagne proprie.

Revisione misurata `1b75825e7243ea8493a4c88719c7b9432eba7581`.

[Riproduzione](commands.txt) · [Comandi registrati](commands.jsonl) · [Generatore](report.py) · [Script grafici](plots.R) · [Test di confronto](comparison-tests.log) · [Impronte delle evidenze conservate](SHA256SUMS) · [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-reference-2026-12-13/SHA256SUMS)
