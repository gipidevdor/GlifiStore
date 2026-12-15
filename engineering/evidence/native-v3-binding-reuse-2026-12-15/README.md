# Riuso del binding delle letture V3

Confronto nativo su Apple M4 arm64, macOS 27.3 (26C62), APFS interno e Apple
Clang 21. Il sorgente precedente coincide con il candidato della
[campagna TEXT inline](../native-v3-inline-text-2026-12-15/README.md).
I due manifesti e le patch identificano il sorgente effettivo oltre alla
revisione di partenza [911bf5a](https://github.com/gipidevdor/GlifiStore/commit/911bf5a97cd1f82f45d8d5760e9c5120e424402c).

## Risultati

| Carico SQL su file | Righe × colonne | Coppie | Prima | Con riuso del binding | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lookup TEXT presente | 1.000 × 2 | 3 | 51,29 µs | 33,54 µs | 0,653 |
| Lookup TEXT assente, intervallo verificato | 1.000 × 2 | 3 | 30,62 µs | 12,42 µs | 0,407 |
| Lookup TEXT presente | 100.000 × 2 | 7 | 52,92 µs | 35,29 µs | 0,666 |
| Lookup TEXT assente, intervallo verificato | 100.000 × 2 | 7 | 30,79 µs | 12,71 µs | 0,411 |
| COUNT(*) ripetuto senza filtro | 100.000 × 2 | 3 | 19,00 µs | 0,583 µs | 0,031 |
| FETCH FIRST 0 ROWS ONLY ripetuto | 100.000 × 2 | 3 | 18,96 µs | 0,375 µs | 0,020 |

La sonda crea un file V3 nuovo per processo, con una chiave primaria TEXT
e un payload BIGINT, e alterna l'ordine dei bracci tra le coppie. Dopo il
commit verifica 64 chiamate preliminari, poi misura 1.024 chiamate per
processo e verifica colonne, cardinalità, valori e ordine. Per l'assenza
le chiavi appartengono all'intervallo oltre il massimo della fixture.
COUNT(*) riusa un conteggio della directory già verificato.
FETCH a zero misura il costo della SELECT senza produrre righe o
richiedere pagine dati. Tutti i casi misurano il percorso SQL pubblico.

I valori per braccio sono mediane delle mediane di processo. L'ultima
colonna usa la mediana dei rapporti delle singole coppie. Il picco RSS
comprende il popolamento e la verifica. A 100.000 righe resta tra
15,45 e 15,66 MiB nelle mediane dei bracci. Le lunghezze e le allocazioni
del file coincidono per ciascuna forma.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/2dd877604c8597da49c722e807d9bca5462ec669/engineering/evidence/native-v3-binding-reuse-2026-12-15/summary.csv) · [52 osservazioni](https://github.com/gipidevdor/GlifiStore/blob/2dd877604c8597da49c722e807d9bca5462ec669/engineering/evidence/native-v3-binding-reuse-2026-12-15/raw.jsonl.gz) · [Ambiente e impronte](environment.json)

## Controllo della prima lettura

La sonda di scala usa tre coppie per layout e verifica le sei query,
il rollback, la riapertura e il ritiro del WAL. La prima COUNT(*)
segue il commit o il consolidamento ed è la prima query della serie.
La seconda colonna di tempi riassume cinque chiamate ripetute per
processo. La preparazione può scaldare la cache del sistema operativo.

| Layout e dimensioni | Coppie | Prima COUNT(*) prima → dopo | COUNT(*) ripetuta prima → dopo |
| --- | ---: | ---: | ---: |
| Delta, 1.000 × 3 | 3 | 138,04 µs → 140,83 µs | 21,38 µs → 2,62 µs |
| Consolidato, 100.000 × 30 | 3 | 6,30 ms → 6,61 ms | 25,96 µs → 1,50 µs |

I rapporti appaiati per la prima chiamata variano tra 0,917 e 1,466 nel
delta e tra 0,988 e 1,106 nel consolidato. Le tre coppie per forma
documentano la variabilità della prima lettura.

[Tabella di controllo](https://github.com/gipidevdor/GlifiStore/blob/2dd877604c8597da49c722e807d9bca5462ec669/engineering/evidence/native-v3-binding-reuse-2026-12-15/count-summary.csv) · [12 osservazioni di scala](https://github.com/gipidevdor/GlifiStore/blob/2dd877604c8597da49c722e807d9bca5462ec669/engineering/evidence/native-v3-binding-reuse-2026-12-15/count-scale.jsonl.gz) · [Riproduzione del controllo](cold-count-commands.txt)

## Riuso e verifiche

La cache per file conserva al massimo quattro binding verificati.
Ogni binding possiede i metadati decodificati e le colonne SQL immutabili.
Il riuso richiede lo stesso oggetto epoch e la sua generazione, la stessa
autorità del file, lo stesso nome di tabella, una quota di schema uguale
e richieste di pagina sufficienti. Il registro verifica il proprietario
effettivo dell'epoch prima che il cursore pubblichi un binding. Salute del
file, addebiti, stato del cursore,
binding dei parametri e letture effettive dei dati si verificano a ogni
chiamata. La cache usa riferimenti deboli agli epoch.

Il test del cursore confronta le quote esatte e quelle insufficienti,
la precedenza degli errori e i valori dei lookup presenti e assenti.
Controlla anche l'epoch di un altro file con coordinate uguali, il
successore, l'epoch precedente trattenuto e l'alias dello stesso
blocco di controllo verso un altro oggetto epoch.
[Modello del cursore](../../../docs/spec/models/v3-paged-table-read.md#reusable-native-select-binding)

Il profilo storico richiede macOS 26B131. Il runner ha rifiutato
l'ammissione del Mac aggiornato a 26C62. Il contratto e le sue soglie
conservano i valori fissati. La campagna sopra confronta i due sorgenti
con gli stessi confini di misura sul sistema attuale.
[Esito dell'ammissione al profilo protetto](protected-admission.log)

## Verifica integrata

Sono passati 89 test Release, 86 test ASan/UBSan, 24 test ThreadSanitizer
e la prova del pacchetto installato. Sono passati l'analisi di tutti i
target nativi abilitati, il controllo della formattazione e Doxygen.
La revisione ha aggiunto la verifica del proprietario registrato
dell'epoch. Le misure e i profili conservati usano il sorgente definitivo.

[Release](release.log) · [ASan/UBSan](verify-tests.log) · [ThreadSanitizer](races-tests.log) · [Pacchetto C++](verify-consumer.log) · [Analisi](analyze-build.log) · [Documentazione](documentation.log) · [Doxygen](doxygen.log)

## Riproduzione

[Comandi](binding-commands.txt) · [Sorgenti prima](prior-source-sha256.txt) · [Sorgenti candidato](candidate-source-sha256.txt) · [Impronte](SHA256SUMS)

Le tabelle e le osservazioni di questa campagna restano accessibili al commit Git
`2dd877604c8597da49c722e807d9bca5462ec669`. [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/2dd877604c8597da49c722e807d9bca5462ec669/engineering/evidence/native-v3-binding-reuse-2026-12-15/SHA256SUMS)

Le osservazioni della campagna del 13 dicembre sono disponibili nel commit
Git `ba427beead25c0a1d4327c762d71ba4eee844be4`.
[Archivio Git della campagna precedente](../native-v3-paged-read-reuse-2026-12-13/README.md#archivio-git)
