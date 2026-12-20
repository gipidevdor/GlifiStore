# Costruzione densa registrata, checkpoint e trasferimenti V3

Evidenza `GFS-EVID-NATIVE-V3-DENSE-CONSTRUCTION-20261219`.
Campagna Release del 19 dicembre 2026 su Apple M4 arm64, macOS 27.3
(26C62), APFS, Apple Clang build 21000503, SDK 270300, libc++ 220106.
Il confronto usa l'esatto sorgente della [campagna precedente](../native-v3-checked-streams-2026-12-19/README.md),
conservato nel commit locale immutabile
`70a9d31de9a945d93e26648dca1698bfc77766c9`, manifesto di produzione
SHA-256 `83a94da23c0b095b814b5f01aa8ccd7117d346c1910eebd8a35e53f7b977b1b6`.
Il manifesto SHA-256 del candidato finale è
`64e956ca95f3d0c4d838cc637efa74902010a6c7486b332881d5d68f4c832c42`.
Entrambi i bracci usano la stessa combinazione nativa e il medesimo motore
SQL di riferimento.

Le osservazioni grezze e le tabelle di questa campagna storica sono
conservate nella [revisione immutabile](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/README.md), con il
[manifesto di integrità originale](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/SHA256SUMS). Il checkout
attuale conserva la descrizione e le evidenze di correttezza.

## Cambiamenti e obblighi verificati

- La sostituzione canonica completa produce una testimonianza limitata
  per le tabelle di BIGINT non nullable, al massimo 32 colonne, con chiave primaria unaria e
  sequenze consecutive di chiavi signed e RowId. La testimonianza,
  comprendente il descrittore esatto, diventa utilizzabile soltanto dopo
  il commit riconosciuto della generazione nativa registrata. Le finestre
  crescenti idonee su al massimo 128 chiavi accedono alle coordinate
  selezionate con letture verificate sotto un limite separato. Per un
intervallo non vuoto ogni accesso indipendente richiede almeno 256 righe
nella sequenza completa. Questa ammissione di costo preserva il percorso
sequenziale per intervalli piccoli poco selettivi, come il JOIN da 16
chiavi su 1.000 righe. Le esecuzioni ammesse addebitano
  il lavoro logico della scansione ordinaria prima delle proiezioni e
  dell'ordinamento. Un tentativo respinto conserva la scansione originale
  e i suoi errori. La testimonianza non è persistita e il modello delimita
  il dominio dell'owner immutabile e il rischio residuo delle riletture
  fisiche evitate. [Letture](../../../docs/spec/models/v3-paged-table-read.md) ·
  [Finestre](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md) ·
  [JOIN](../../../docs/spec/models/v3-paged-joins.md).
- Il checkpoint transazionale completo è condiviso come oggetto immutabile
  sotto il mutex di commit, entro un'entrata e 128 tabelle, associato
  all'esatto control block dell'epoch registrato senza trattenerlo in vita.
  Un'estensione fornita deve coincidere interamente; il risultato di una
  misurazione indipendente copre anche il caso senza estensione fornita.
  Le verifiche di geometria, chiavi composte, salute del file e mutazioni
  private seguono il modello originale. [Checkpoint](../../../docs/spec/models/v3-private-paged-sql.md).
- Il cursore proiettato BIGINT unario alimenta il passaggio SUM e il
  raggruppamento selezionato con valori signed nativi. La visita completa
  delle foglie paginata consente di contare le righe con i controlli di
  recapito e limiti originali. I blocchi completi non nullable possono
  essere decodificati in un trasferimento tipizzato, con gli stessi
  controlli di validità e fallback per le forme non ammesse. Il log
  di compilazione conserva l'oggetto Release esatto e le istruzioni
  NEON generate nelle ricostruzioni a larghezza allineata.
  [Cursore](../../../docs/spec/models/v3-row-cursor.md) ·
  [Blocchi BIGINT](../../../docs/spec/models/bigint-column-block.md).
- La trasposizione consolidata legge le righe BIGINT della sorgente privata
  come flussi canonici già verificati. L'estensione strided è ammessa con
  divisione e resto prima di esporre la destinazione. Le righe di tag o
  tipi diversi ritornano al decoder e alle verifiche ordinarie. I test
  confrontano gli interi file main per row layout e per segmenti con
  gruppo completo e coda parziale, includendo il fallback e il primo
  errore. [Sostituzione](../../../docs/spec/models/v3-streamed-table-replacement.md).
- La promozione dei frame privati residenti trasferisce la sequenza
  contigua con un solo trasferimento all-or-none sul piano logico. Una
  scrittura parziale non avanza l'estensione riconosciuta. Per grandi
  commit staged da almeno 256 immagini, un buffer limitato a 33 pagine può essere riusato per
  finestre fino a 32 frame. Le ammissioni, verifiche CRC, WAL, ordine
  delle sincronizzazioni e recupero seguono la decisione aggiornata;
  i casi corti e la recovery conservano il profilo ordinario. La prova
  di errore verifica scritture parziali e recupero con immagini identiche.
  [Trasferimenti](../../../docs/spec/models/v3-bulk-commit-transfer.md) ·
  [Staging](../../../docs/spec/models/v3-private-commit-staging.md).

La prima variante della costruzione densa era ammessa anche quando la
sequenza completa era piccola. Sulle cinque coppie stock a 1.000×3,
il primo JOIN delta passava da 173,92 a 320,58 µs, +69,9% in mediana
appaiata, con rapporti tra 1,414 e 1,920. La causa osservabile nella
strategia era la ripetizione delle ricerche directory indipendenti per
16 chiavi su una sorgente di sole 1.000 righe. È stata aggiunta la
condizione di costo della selettività prima di ogni tentativo, mantenendo
la visita sequenziale per le forme poco selettive. Le 25 osservazioni
iniziali del piccolo carico sono conservate come diagnostica della
variante respinta, con manifesto e patch della sua esatta versione
`c8102bf24c0f95a46007477ee935a73c5e84b72263c021be9bfa474b60e07a1b`.
La campagna finale ricompila i sorgenti accettati e comprende anche i
controlli 10.000×3 e 10.000×30.

[Diagnostica delle ammissioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/small-admission-rejection-summary.csv) ·
[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/small-admission-rejection-raw.jsonl.gz) ·
[Manifesto della variante](small-admission-rejection-candidate-source-sha256.txt) ·
[Patch](small-admission-rejection-candidate-source.patch.gz)

## Confronto SQL durevole

85 processi stock, cinque coppie a 1.000×3 e tre coppie per ciascuna
delle quattro forme 10.000×3, 10.000×30, 100.000×30 e 1.000.000×30.
Ogni processo verifica i risultati esatti delle sei query, il rollback,
la riapertura, il numero di righe e il ritiro del WAL. Le letture ripetute
riportano la mediana delle cinque chiamate per processo. Il commit del
riferimento comprende il checkpoint e il picco RSS appartiene al processo
intero. Le tabelle riportano mediane per profilo; nel CSV sono registrati
anche rapporti appaiati per ogni metrica, i minimi e i massimi.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/scale-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/scale-raw.jsonl.gz) ·
[Ambiente](scale-environment.json) · [Comandi effettivi](scale-commands.jsonl)

### 1.000 righe × 3 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 26,27 ms → 24,89 ms | 25,72 ms → 24,93 ms | 9,30 ms |
| Caricamento SQL | 1,22 ms → 1,21 ms | 1,22 ms → 1,39 ms | 587,33 µs |
| Commit e checkpoint | 17,72 ms → 16,91 ms | 17,86 ms → 17,90 ms | 12,47 ms |
| Consolidamento | — | 19,11 ms → 19,04 ms | — |
| Chiusura e riapertura | 4,59 ms → 4,55 ms | 4,06 ms → 4,03 ms | 1,01 ms |
| BEGIN, UPDATE e rollback | 41,25 µs → 45,67 µs | 50,88 µs → 65,25 µs | 16,71 µs |
| COUNT, prima | 159,12 µs → 158,50 µs | 250,29 µs → 222,04 µs | 17,79 µs |
| COUNT, ripetuto | 1,29 µs → 1,75 µs | 1,25 µs → 1,54 µs | 4,25 µs |
| SUM filtrata, prima | 156,08 µs → 176,17 µs | 239,83 µs → 215,08 µs | 52,17 µs |
| SUM filtrata, ripetuta | 1,83 µs → 2,25 µs | 1,92 µs → 2,17 µs | 40,71 µs |
| GROUP BY COUNT, prima | 253,92 µs → 291,29 µs | 327,38 µs → 310,25 µs | 175,62 µs |
| GROUP BY COUNT, ripetuta | 6,29 µs → 5,25 µs | 5,08 µs → 3,92 µs | 156,62 µs |
| Ricerca puntuale, prima | 59,96 µs → 63,67 µs | 102,08 µs → 97,62 µs | 10,71 µs |
| Ricerca puntuale, ripetuta | 1,42 µs → 1,62 µs | 1,42 µs → 1,50 µs | 6,46 µs |
| Finestra ordinata, prima | 143,08 µs → 193,79 µs | 236,46 µs → 238,92 µs | 44,33 µs |
| Finestra ordinata, ripetuta | 13,58 µs → 14,54 µs | 14,33 µs → 13,46 µs | 34,75 µs |
| Equi-join, primo | 196,79 µs → 238,08 µs | 430,21 µs → 446,50 µs | 42,38 µs |
| Equi-join, ripetuto | 19,71 µs → 21,46 µs | 23,33 µs → 20,75 µs | 19,92 µs |
| Picco RSS processo | 8,34 MiB → 8,19 MiB | 8,94 MiB → 8,94 MiB | 6,81 MiB |
| Dimensione logica file | 0,34 MiB → 0,34 MiB | 0,64 MiB → 0,64 MiB | 0,02 MiB |
| Allocazione fisica fixture | 0,34 MiB → 0,34 MiB | 0,64 MiB → 0,64 MiB | 0,02 MiB |

### 10.000 righe × 3 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 23,73 ms → 25,03 ms | 26,69 ms → 24,43 ms | 9,66 ms |
| Caricamento SQL | 5,53 ms → 5,32 ms | 5,41 ms → 5,20 ms | 4,72 ms |
| Commit e checkpoint | 21,75 ms → 21,17 ms | 22,06 ms → 21,19 ms | 9,38 ms |
| Consolidamento | — | 28,00 ms → 26,96 ms | — |
| Chiusura e riapertura | 4,17 ms → 4,79 ms | 4,06 ms → 4,31 ms | 740,21 µs |
| BEGIN, UPDATE e rollback | 38,83 µs → 40,83 µs | 37,50 µs → 37,46 µs | 27,46 µs |
| COUNT, prima | 564,62 µs → 515,96 µs | 571,62 µs → 513,92 µs | 16,04 µs |
| COUNT, ripetuto | 1,29 µs → 1,50 µs | 1,17 µs → 1,21 µs | 4,67 µs |
| SUM filtrata, prima | 1,06 ms → 1,01 ms | 1,25 ms → 1,12 ms | 311,50 µs |
| SUM filtrata, ripetuta | 1,67 µs → 1,71 µs | 1,54 µs → 1,54 µs | 299,71 µs |
| GROUP BY COUNT, prima | 1,81 ms → 1,79 ms | 1,98 ms → 1,90 ms | 1,33 ms |
| GROUP BY COUNT, ripetuta | 6,12 µs → 2,96 µs | 3,12 µs → 4,96 µs | 1,27 ms |
| Ricerca puntuale, prima | 55,71 µs → 53,96 µs | 80,25 µs → 77,75 µs | 9,04 µs |
| Ricerca puntuale, ripetuta | 1,25 µs → 1,25 µs | 1,12 µs → 1,12 µs | 4,75 µs |
| Finestra ordinata, prima | 835,71 µs → 941,38 µs | 1,20 ms → 1,20 ms | 38,29 µs |
| Finestra ordinata, ripetuta | 11,83 µs → 11,38 µs | 10,79 µs → 11,79 µs | 29,46 µs |
| Equi-join, primo | 900,42 µs → 287,46 µs | 2,26 ms → 304,58 µs | 36,38 µs |
| Equi-join, ripetuto | 18,38 µs → 17,79 µs | 18,04 µs → 17,71 µs | 17,54 µs |
| Picco RSS processo | 11,31 MiB → 9,95 MiB | 13,84 MiB → 11,88 MiB | 7,28 MiB |
| Dimensione logica file | 1,41 MiB → 1,41 MiB | 3,09 MiB → 3,09 MiB | 0,12 MiB |
| Allocazione fisica fixture | 1,41 MiB → 1,41 MiB | 3,09 MiB → 3,09 MiB | 0,12 MiB |

### 10.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 25,08 ms → 26,00 ms | 25,34 ms → 25,00 ms | 10,43 ms |
| Caricamento SQL | 43,34 ms → 43,31 ms | 43,13 ms → 43,28 ms | 29,69 ms |
| Commit e checkpoint | 27,41 ms → 29,85 ms | 26,68 ms → 27,76 ms | 14,21 ms |
| Consolidamento | — | 52,72 ms → 48,17 ms | — |
| Chiusura e riapertura | 4,64 ms → 1,64 ms | 4,72 ms → 4,73 ms | 771,62 µs |
| BEGIN, UPDATE e rollback | 46,33 µs → 47,88 µs | 48,58 µs → 49,54 µs | 17,58 µs |
| COUNT, prima | 555,00 µs → 535,83 µs | 576,79 µs → 518,83 µs | 34,58 µs |
| COUNT, ripetuto | 1,33 µs → 1,04 µs | 1,17 µs → 1,04 µs | 12,79 µs |
| SUM filtrata, prima | 1,61 ms → 1,64 ms | 1,21 ms → 1,14 ms | 335,25 µs |
| SUM filtrata, ripetuta | 1,54 µs → 1,46 µs | 1,62 µs → 1,67 µs | 318,29 µs |
| GROUP BY COUNT, prima | 2,30 ms → 2,34 ms | 1,94 ms → 1,88 ms | 1,33 ms |
| GROUP BY COUNT, ripetuta | 2,62 µs → 2,88 µs | 2,96 µs → 2,62 µs | 1,29 ms |
| Ricerca puntuale, prima | 55,62 µs → 52,71 µs | 233,67 µs → 235,33 µs | 33,00 µs |
| Ricerca puntuale, ripetuta | 2,12 µs → 2,17 µs | 2,67 µs → 2,21 µs | 22,62 µs |
| Finestra ordinata, prima | 1,46 ms → 1,55 ms | 2,73 ms → 2,89 ms | 168,92 µs |
| Finestra ordinata, ripetuta | 35,50 µs → 33,00 µs | 36,42 µs → 32,50 µs | 139,21 µs |
| Equi-join, primo | 67,54 µs → 64,33 µs | 72,50 µs → 68,21 µs | 37,79 µs |
| Equi-join, ripetuto | 15,50 µs → 15,29 µs | 15,29 µs → 18,46 µs | 17,42 µs |
| Picco RSS processo | 16,25 MiB → 17,56 MiB | 17,30 MiB → 18,59 MiB | 8,69 MiB |
| Dimensione logica file | 3,78 MiB → 3,78 MiB | 8,00 MiB → 8,00 MiB | 0,89 MiB |
| Allocazione fisica fixture | 3,78 MiB → 3,78 MiB | 8,00 MiB → 8,00 MiB | 0,89 MiB |

### 100.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 26,16 ms → 26,29 ms | 27,22 ms → 29,35 ms | 12,24 ms |
| Caricamento SQL | 428,54 ms → 429,26 ms | 428,85 ms → 425,64 ms | 325,41 ms |
| Commit e checkpoint | 145,02 ms → 131,15 ms | 139,25 ms → 136,14 ms | 36,02 ms |
| Consolidamento | — | 379,31 ms → 340,40 ms | — |
| Chiusura e riapertura | 5,43 ms → 5,23 ms | 3,66 ms → 5,63 ms | 917,62 µs |
| BEGIN, UPDATE e rollback | 71,25 µs → 66,33 µs | 68,38 µs → 59,08 µs | 27,12 µs |
| COUNT, prima | 4,98 ms → 4,52 ms | 5,05 ms → 4,32 ms | 2,61 ms |
| COUNT, ripetuto | 1,04 µs → 1,04 µs | 1,04 µs → 1,12 µs | 1,99 ms |
| SUM filtrata, prima | 17,44 ms → 17,44 ms | 12,98 ms → 11,58 ms | 5,39 ms |
| SUM filtrata, ripetuta | 1,79 µs → 1,92 µs | 1,75 µs → 1,83 µs | 5,31 ms |
| GROUP BY COUNT, prima | 17,33 ms → 16,84 ms | 12,37 ms → 11,47 ms | 20,12 ms |
| GROUP BY COUNT, ripetuta | 3,54 µs → 2,75 µs | 3,29 µs → 2,75 µs | 20,03 ms |
| Ricerca puntuale, prima | 75,96 µs → 78,12 µs | 277,67 µs → 266,25 µs | 57,33 µs |
| Ricerca puntuale, ripetuta | 2,71 µs → 2,25 µs | 2,50 µs → 2,25 µs | 21,88 µs |
| Finestra ordinata, prima | 16,18 ms → 1,78 ms | 25,94 ms → 1,98 ms | 176,50 µs |
| Finestra ordinata, ripetuta | 35,50 µs → 32,25 µs | 34,17 µs → 35,08 µs | 141,12 µs |
| Equi-join, primo | 86,17 µs → 71,08 µs | 93,50 µs → 68,29 µs | 41,71 µs |
| Equi-join, ripetuto | 16,58 µs → 15,00 µs | 16,08 µs → 20,00 µs | 17,83 µs |
| Picco RSS processo | 16,62 MiB → 13,23 MiB | 19,41 MiB → 14,09 MiB | 11,58 MiB |
| Dimensione logica file | 35,67 MiB → 35,67 MiB | 74,72 MiB → 74,72 MiB | 8,97 MiB |
| Allocazione fisica fixture | 35,67 MiB → 35,67 MiB | 74,72 MiB → 74,72 MiB | 8,97 MiB |

### 1.000.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 28,44 ms → 26,83 ms | 39,85 ms → 29,78 ms | 15,14 ms |
| Caricamento SQL | 4,16 s → 4,21 s | 4,20 s → 4,19 s | 3,22 s |
| Commit e checkpoint | 1,20 s → 1,13 s | 1,17 s → 1,15 s | 116,72 ms |
| Consolidamento | — | 3,73 s → 3,28 s | — |
| Chiusura e riapertura | 1,68 ms → 8,63 ms | 5,16 ms → 4,40 ms | 1,02 ms |
| BEGIN, UPDATE e rollback | 75,00 µs → 72,08 µs | 81,96 µs → 73,29 µs | 26,50 µs |
| COUNT, prima | 53,81 ms → 48,64 ms | 50,28 ms → 44,75 ms | 24,66 ms |
| COUNT, ripetuto | 1,50 µs → 1,04 µs | 1,17 µs → 1,08 µs | 24,20 ms |
| SUM filtrata, prima | 170,45 ms → 176,45 ms | 133,74 ms → 117,55 ms | 61,01 ms |
| SUM filtrata, ripetuta | 1,54 µs → 1,58 µs | 1,58 µs → 1,62 µs | 58,88 ms |
| GROUP BY COUNT, prima | 167,16 ms → 181,05 ms | 129,68 ms → 126,80 ms | 223,93 ms |
| GROUP BY COUNT, ripetuta | 2,88 µs → 2,75 µs | 2,92 µs → 2,79 µs | 213,87 ms |
| Ricerca puntuale, prima | 102,83 µs → 95,17 µs | 323,38 µs → 299,79 µs | 93,71 µs |
| Ricerca puntuale, ripetuta | 2,54 µs → 2,08 µs | 2,62 µs → 2,25 µs | 23,42 µs |
| Finestra ordinata, prima | 161,86 ms → 2,34 ms | 271,59 ms → 2,79 ms | 177,92 µs |
| Finestra ordinata, ripetuta | 33,96 µs → 32,08 µs | 39,29 µs → 32,62 µs | 138,33 µs |
| Equi-join, primo | 89,58 µs → 76,38 µs | 94,88 µs → 77,71 µs | 39,42 µs |
| Equi-join, ripetuto | 16,62 µs → 15,00 µs | 17,38 µs → 16,42 µs | 17,79 µs |
| Picco RSS processo | 16,73 MiB → 13,25 MiB | 19,52 MiB → 14,16 MiB | 11,73 MiB |
| Dimensione logica file | 354,98 MiB → 354,98 MiB | 743,92 MiB → 743,92 MiB | 89,72 MiB |
| Allocazione fisica fixture | 368,05 MiB → 368,11 MiB | 752,05 MiB → 752,11 MiB | 95,23 MiB |

## Risultati principali

A un milione di righe × 30 colonne, la prima finestra ordinata su una
costruzione densa registrata scende da 161,86 a 2,34 ms in delta e da
271,59 a 2,79 ms in consolidato. Le mediane appaiate corrispondono a
una riduzione del 98,55% e del 98,97%, circa 69× e 97×. Il riferimento
richiede 177,92 µs sullo stesso carico. La query ripetuta a finestra già
trattenuta richiede rispettivamente 32,08 e 32,63 µs.

Il picco RSS scende da 16,73 a 13,25 MiB in delta e da 19,52 a 14,16 MiB
in consolidato, −20,54% e −27,38% nelle mediane appaiate. Il riferimento
richiede 11,73 MiB. Le estensioni logiche dei file restano identiche
tra le revisioni V3, circa 354,98 e 743,92 MiB, rispetto a 89,72 MiB del
riferimento. L'allocazione fisica delle due fixture cresce di 65.536 byte
nelle osservazioni da un milione di righe. Il commit e checkpoint stock
scendono del 5,86% e 2,37% in mediana appaiata. Il consolidamento scende
da 3,73 a 3,28 s (−12,1% appaiato). Il riferimento completa il commit e
checkpoint in circa 117 ms.

A un milione di righe la prima COUNT scende del 5,1% e 10,7% in mediana
appaiata. La prima SUM consolidata passa da 133,74 a 117,55 ms (−12,1%);
la SUM delta varia da 170,45 a 176,45 ms con rapporto appaiato 1,044
(minimo 0,951, massimo 1,055). Il GROUP BY ripetuto resta nell'intervallo
2,75–2,79 µs nei due layout, a fronte di 213,87 ms del riferimento.
La prima ricerca puntuale scende da 102,83 a 95,17 µs in delta e da
323,38 a 299,79 µs in consolidato. Il JOIN stock ripetuto prende
15,00 e 16,42 µs, rispetto ai 17,79 µs del riferimento.

### Controlli piccoli e divari residui

La limitazione della nuova ammissione riduce la regressione osservata
del primo JOIN delta a 1.000×3 da +69,9% della variante iniziale a +16,9%
in mediana appaiata nel candidato finale (196,79 → 238,08 µs). Il delta
mostra anche una maggiore latenza della prima finestra a 1.000×3
(143,08 → 193,79 µs, +27,1% appaiato) e a 10.000×3 (835,71 → 941,38 µs,
+12,6% appaiato). Queste forme seguono il percorso ordinario della
finestra; il dato costituisce un divario ancora aperto. A 10.000×3 il
JOIN selettivo iniziale passa da 900,42 a 287,46 µs, e in consolidato
da 2,26 ms a 304,58 µs (−68,1% e −86,5% appaiato). A 10.000×30 il
JOIN iniziale in entrambi i layout ha rapporti appaiati di 0,953 e 0,941;
il picco RSS cresce rispettivamente del 7,8% e del 7,5%.

La riapertura stock delta a un milione di righe varia da 1,68 a 8,63 ms
(rapporto appaiato 4,830), e quella consolidata da 5,16 a 4,40 ms
(0,854). A 100.000 righe la riapertura stock consolidata aumenta del
37,3% appaiato. La misura stock include la distruzione dell'owner e
la nuova apertura dopo tutte le query precedenti. Il controllo isolato
riporta anche l'apertura separata: le coppie a 100.000 righe hanno
intervalli sovrapposti, con mediana appaiata 1,207 e 0,859. La precedente
scansione completa della finestra modifica anche la preparazione fisica
rispetto alla ricerca selettiva. La causa della variazione di riapertura
stock resta indeterminata, e i risultati completi sono conservati.

La latenza delle prime letture su tabelle riaperte, il salto tra una
finestra selettiva da 2–3 ms e il riferimento, le letture SUM, il commit
fisico e l'estensione delle pagine persistite sono i divari residui
maggiori su carichi grandi. Le differenze delle prime letture con
sorgenti piccole richiedono ulteriore riduzione del costo del cursore
ordinario.

## Controllo della prima finestra sul proprietario appena pubblicato

Venti processi indipendenti a 100.000×30, cinque coppie per layout.
Ogni osservazione crea e pubblica il database, esegue la prima finestra
sullo stesso owner senza precedenti query SQL, chiude, riapre e ripete
la prima finestra. I risultati, l'ordine, la diagnostica e le impronte
main/WAL vengono verificati; il calcolo SHA è esterno ai timer e scalda
la cache fisica del file in entrambi i bracci.

| Carico | Delta prima → dopo | Consolidato prima → dopo |
| --- | ---: | ---: |
| Prima finestra sull'owner appena pubblicato | 16,39 → 1,90 ms | 26,42 → 2,30 ms |
| Prima finestra dopo riapertura | 15,95 → 16,84 ms | 26,29 → 27,61 ms |
| Picco RSS al primo risultato | 15,94 → 12,77 MiB | 18,73 → 13,61 MiB |

Le mediane appaiate della finestra sull'owner registrato sono 0,116 e
0,086. Dopo la riapertura, il percorso ordinario ha rapporti appaiati
1,044 e 1,053. Tutte le coppie sulla costruzione registrata migliorano.

[Tabella finestre](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/window-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/window-raw.jsonl.gz) ·
[Ambiente](window-environment.json) · [Probe](window-control.cpp)

## Controllo indipendente JOIN dopo riapertura

Quaranta processi con cinque coppie per layout e per preparazione,
100.000×30. Le due serie misurano il primo JOIN senza finestra
preparata e dopo finestra, su una copia immutabile del file. I
risultati e tutte le impronte delle fixture coincidono.

| Carico | Delta prima → dopo | Consolidato prima → dopo |
| --- | ---: | ---: |
| Primo JOIN senza finestra | 16,01 → 17,39 ms | 24,26 → 24,82 ms |
| Primo JOIN dopo finestra | 113,21 → 119,54 µs | 126,46 → 117,58 µs |

I rapporti appaiati del primo JOIN isolato sono 1,086 e 1,029, e
quelli dopo la finestra 1,023 e 0,972. La costruzione non viene
conservata attraverso una nuova apertura, che rimane un carico
ordinario. Tutte le coppie delta della prima query isolata mostrano
la variazione della latenza e sono registrate integralmente.

[Tabella JOIN](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/join-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/join-raw.jsonl.gz) ·
[Ambiente](join-environment.json)

## Checkpoint transazionale dopo riapertura

Ventiquattro processi a 100.000×30, tre coppie per layout e per modalità.
Ogni processo verifica quattro operazioni BEGIN, UPDATE e rollback con
ricerca puntuale esatta, e identiche immagini main e WAL prima e dopo.
Il controllo distingue l'owner appena riaperto senza censimento
fornito dal caso in cui il census viene preparato tramite un CREATE
duplicato respinto prima dei timer.

| Misura | Delta prima → dopo | Consolidato prima → dopo |
| --- | ---: | ---: |
| Primo rollback senza estensione fornita | 1,683 → 1,659 s | 1,696 → 1,665 s |
| Rollback successivi, senza estensione fornita | 1,684 s → 8,38 µs | 1,700 s → 8,13 µs |
| Primo rollback con estensione fornita | 60,33 → 59,96 µs | 58,04 → 62,79 µs |
| Rollback successivi, con estensione fornita | 35,54 → 5,79 µs | 31,50 → 5,96 µs |

Le prime transazioni prive di estensione continuano a misurare e
verificare la sorgente integralmente. Una volta ammesso il checkpoint
indipendente, le ripetizioni sullo stesso epoch riusano proprio quel
risultato. Nelle tre coppie il rapporto appaiato delle ripetizioni è
4,958×10⁻⁶ e 4,780×10⁻⁶. Con l'estensione fornita le ripetizioni
migliorano dell'80,7% e dell'82,4% in mediana appaiata. Il picco RSS di
queste fixture varia di meno dell'1% in mediana appaiata.

[Tabella checkpoint](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/checkpoint-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/checkpoint-raw.jsonl.gz) ·
[Ambiente](checkpoint-environment.json) · [Probe](checkpoint-control.cpp)

## Pianificazione e trasporto durevole isolati

Il controllo planner a 30 colonne usa 26 processi (5 coppie a 1.000 e
100.000 righe, 3 a un milione). Verifica tutti i valori riaperti,
tre chiavi e l'identica immagine main e WAL. A un milione di righe
misura separatamente i tempi di pianificazione e pubblicazione:

| Planner, un milione × 30 | Prima | Dopo | Mediana appaiata |
| --- | ---: | ---: | ---: |
| Pianificazione | 653,24 ms | 677,29 ms | +3,68% |
| Pubblicazione WAL e main | 514,97 ms | 466,96 ms | −9,32% |
| Commit complessivo | 1,185 s | 1,153 s | −2,70% |
| Picco RSS a fine commit | 14,44 MiB | 11,05 MiB | −23,48% |

La preparazione conserva la stessa quantità di pagine e la stessa
immagine finale. La costruzione della testimonianza e il nuovo
trasferimento complessivo sono inclusi nella misurazione del candidato.
I rapporti della pianificazione variano da 0,997× a 1,074×. Il
caricamento privato a 1.000 righe mostra anche una variazione del
+22,0% appaiato, riportata nella tabella completa.

[Tabella planner](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/planner-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/planner-raw.jsonl.gz) ·
[Ambiente](planner-environment.json) · [Probe](private-planner.cpp)

Il controllo del trasporto staged usa 56 processi (sette coppie per
ciascuno dei quattro carichi), con il medesimo encoder indipendente e
verifica della destinazione riaperta. La soglia è 256 pagine per il
trasferimento opzionale più ampio. Tre pagine e la sorgente residente
mantengono le finestre precedenti.

| Carrier e sorgente | Commit prima → dopo | Mediana appaiata | Picco RSS prima → dopo |
| --- | ---: | ---: | ---: |
| Staged sparse, 3 frame | 15,93 → 15,67 ms | 1,000× | 4,16 → 4,17 MiB |
| Staged sparse, 4.097 frame | 111,20 → 101,69 ms | 0,918× | 4,22 → 4,64 MiB |
| Staged dense, 4.097 frame | 109,38 → 99,40 ms | 0,894× | 4,20 → 4,64 MiB |
| Residente sparse, 4.097 frame | 75,21 → 74,97 ms | 1,002× | 68,09 → 68,11 MiB |

Il commit grande staged migliora dell'8,2% e 10,6% in mediana
appaiata. La memoria temporanea in questo controllo isolato cresce
circa 0,42–0,44 MiB, coerente con la finestra più ampia. L'estensione
scratch, l'allocazione e la codifica delle pagine mantengono gli stessi
valori; nelle prove short e residenti i rapporti di commit restano
attorno a 1. Il picco delle fixture SQL complete diminuisce grazie alla
promozione contigua e alla preparazione residente limitata.

[Tabella staged](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/staged-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/fce64eb7ba4523cd34c449bf822648e84b7565f8/engineering/evidence/native-v3-dense-construction-2026-12-19/staged-raw.jsonl.gz) ·
[Ambiente](staged-environment.json) · [Probe](staging-preparation.cpp)

## Anomalie di acquisizione del lock

Nella prima raccolta finale delle finestre l'ultima osservazione
consolidata del candidato restituisce `database is already open`. Le
19 osservazioni precedenti erano valide. L'intera serie è stata
ripetuta su un nuovo albero di fixture e tutte le 20 osservazioni sono
riuscite. Durante lo staged isolato lo stesso esito compare nel braccio
precedente, residente sparse 4.097 frame, coppia 3. La raccolta staged
è stata ripetuta integralmente usando una directory temporanea privata
in `/private/var/tmp`, sul medesimo volume APFS `/dev/disk3s5` del
checkout. Anche il controllo checkpoint finale usa quel parent.
Tutte le 56 osservazioni staged e le 24 checkpoint sono riuscite.

La diagnostica indica `flock(LOCK_EX|LOCK_NB)` con contesa del lock.
L'audit indipendente ha controllato owner pubblici, transazioni,
checkpoint, cache e rilascio del descrittore; non ha identificato un
percorso riproducibile di trattenimento. Il punto esatto della contesa
non è identificato dai messaggi del probe. I log delle due raccolte
interrotte vengono trattenuti e le tabelle accettate contengono le
sole serie complete, con i timer e il codice invariati tra i bracci.

[Log finestra](window-busy-diagnostic.log) · [Comandi finestra](window-busy-commands.jsonl)
· [Log staged](staged-busy-diagnostic.log) · [Comandi staged](staged-busy-commands.jsonl)

## Verifica e qualificazione

Il validatore indipendente ricompone le fixture, le somme/digest, le
cardinalità, la composizione delle coppie, gli esiti e le latenze,
la memoria, gli hash dei file e tutte le righe statistiche ricavate
dai risultati grezzi. Tutte le 251 osservazioni accettate (85 scala,
40 JOIN, 20 finestra, 24 checkpoint, 26 planner, 56 staged) superano
gli oracoli previsti. Entrambe le revisioni hanno manifesti identici
fra i rispettivi sei runner. Le 25 osservazioni del piccolo controllo
iniziale sono diagnostica separata della strategia di ammissione respinta.

- Release: 90 test superati.
- ASan/UBSan: 87 test superati.
- ThreadSanitizer: 25 test superati.
- Consumer C++23 Release e ASan/UBSan: entrambi superati.
- Analisi statica su tutti i target abilitati e controllo C++23: superati.

La costruzione incrementale iniziale aveva riutilizzato un oggetto
precedente del fault engine e il linker ha segnalato un simbolo mancante.
La successiva build Release pulita ha ricompilato tutti i target. Il
controllo statico ha inoltre segnalato una costante SQL del test JOIN
come dead store; la query letterale identica è stata passata direttamente
alla funzione. I log originali e le ricompilazioni sono conservati.
Dopo la nuova ammissione di costo e le prove pubbliche a due chiavi,
tutti i profili sono stati eseguiti nuovamente sul candidato finale.
Il log del decoder vettoriale mostra l'oggetto Release effettivo, il
suo digest e le istruzioni NEON emesse dal compilatore; il suo hash
resta identico dopo la nuova ammissione. Le misure si riferiscono agli
interi carichi nativi osservati.

Il [contratto prestazionale protetto](../../../docs/spec/models/native-performance-invariants.md)
richiede macOS 26B131. Il runner ha prodotto un esito inconcludente
con la build locale 26C62. Le osservazioni accoppiate sono prove native
locali con input e oracoli fissi; restano aperti gli obblighi formali
e la qualificazione fisica della durabilità.

[Validazione indipendente](validator-final.log) · [Ammissione](protected-admission.log)
· [Release](release-accepted-tests.log) · [ASan/UBSan](sanitizers-accepted-tests.log)
· [ThreadSanitizer](tsan-accepted-tests.log) · [Analisi](analyze-guard-build.log.gz)
· [Analisi test finale](analyze-guard-public-build.log.gz)
· [Consumer Release](release-consumer.log) · [Consumer ASan/UBSan](sanitizers-consumer.log)
· [Decoder NEON](dense-copy-codegen.log) · [Assurance](assurance.log)
· [Formato](format.log) · [Documentazione](documentation.log)
· [Workflow](workflows.log) · [Doxygen](doxygen.log)

## Riproduzione e integrità

[Comandi](commands.txt) · [Sorgenti prima](prior-source-sha256.txt) ·
[Sorgenti candidato](candidate-source-sha256.txt) · [Patch candidato](candidate-source.patch.gz)
· [Commit locale](prior-snapshot-commit.txt) · [Impronte](SHA256SUMS)
