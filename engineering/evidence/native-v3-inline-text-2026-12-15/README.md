# Letture TEXT inline su V3

Confronto nativo su Apple M4 arm64, macOS 27.3 (26C62), APFS interno e Apple
Clang 21. Entrambi i sorgenti partono da [911bf5a](https://github.com/gipidevdor/GlifiStore/commit/911bf5a97cd1f82f45d8d5760e9c5120e424402c).
Il braccio precedente comprende anche l'iterazione locale del 13 dicembre.
Le patch dei due bracci e i manifesti identificano i sorgenti effettivi.

## Risultati

| Carico TEXT su file | Righe × colonne | Coppie | Prima | Candidato | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: | ---: | ---: |
| Intervallo isolato di 16 righe | 1.000 × 2 | 3 | 206,56 µs | 126,42 µs | 0,619 |
| Intervallo isolato di 16 righe | 100.000 × 2 | 7 | 17,52 ms | 9,63 ms | 0,552 |
| Prima ricerca di chiave assente | 1.000 × 2 | 3 | 281,38 µs | 194,67 µs | 0,684 |
| Prima ricerca di chiave assente | 100.000 × 2 | 7 | 18,89 ms | 10,70 ms | 0,576 |
| Prima ricerca assente con una chiave overflow | 100.000 × 2 | 3 | 18,87 ms | 10,67 ms | 0,566 |

Ogni coppia usa lo stesso insieme di righe e alterna l'ordine dei bracci.
Ogni processo crea e commette un proprio file V3, controlla il ritiro del
WAL ed esegue un solo tipo di lettura. L'intervallo verifica 64 finestre
prima del timer e misura 64 chiamate con verifica esatta dopo ciascuna.
La prima ricerca assente misura una sola query prima di qualsiasi altra
lettura SQL nello stesso processo. Il popolamento può scaldare la cache
del sistema operativo. Il controllo overflow sostituisce una sola chiave
con una stringa di 2.060 byte e ne verifica la rilettura dopo il timer.

Le colonne di latenza riportano le mediane di processo per braccio.
Il rapporto è la mediana dei rapporti tra le singole coppie. A 100.000
righe, per l'intervallo, la mediana dei picchi RSS è 15,81 → 15,80 MiB.
Per la prima assenza è 15,61 → 15,56 MiB. Il picco comprende preparazione,
query e verifica. Le lunghezze e le allocazioni dei file coincidono
in ogni forma misurata.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/a03f246f72203c6cc6c4927af7786a3eb2045819/engineering/evidence/native-v3-inline-text-2026-12-15/summary.csv) · [46 osservazioni](https://github.com/gipidevdor/GlifiStore/blob/a03f246f72203c6cc6c4927af7786a3eb2045819/engineering/evidence/native-v3-inline-text-2026-12-15/raw.jsonl.gz) · [Ambiente e impronte](environment.json)

## Percorso di lettura

Il filtro ammette una tabella a righe con una sola colonna TEXT non nulla e
le altre colonne BIGINT non nulle. Il decoder confronta i byte della chiave
nella pagina già validata. Il controllo dei tag BIGINT riusa il validatore
NEON su Apple Silicon e la sua coda scalare. L'assenza e le righe fuori
dall'intervallo possono evitare l'allocazione di una riga di valori.
Le righe selezionate passano al proiettore e all'ordinamento ordinari.

La scansione continua a controllare ogni record raggiunto, con gli stessi
addebiti per pagine, byte, visite e predicato. I record con overflow, budget
insufficiente o un tag inatteso passano al decoder completo, che sceglie
la prima diagnostica. Il test confronta esplicitamente l'errore nel tag
BIGINT di una riga esclusa e copre pure chiavi binarie, ordinamento,
paginazione, snapshot e limiti esatti di byte.

[Valori su pagina](../../../docs/spec/models/v3-row-values.md) · [Cursore V3](../../../docs/spec/models/v3-paged-table-read.md) · [Intervalli e ordinamento](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md)

## Contratto protetto

Il profilo storico richiede la build macOS 26B131. Il runner ha rifiutato
l'ammissione del Mac aggiornato a 26C62, con il contratto originale e le
sue soglie intatti. Le misure appaiate sopra confrontano i due sorgenti
sul Mac attuale. L'intervallo TEXT continua a percorrere la directory
dello snapshot e a verificarne tutti i record raggiunti.
[Esito dell'ammissione](protected-admission.log)

## Verifica

Sono passati 89 test Release, 86 test ASan/UBSan, 24 test ThreadSanitizer
e la prova del pacchetto installato. Sono passati il controllo della
formattazione, l'analisi di tutti i target nativi abilitati e Doxygen.
La prima configurazione dell'analisi ha selezionato la libreria del SDK,
che non esportava l'API di limite richiesta. L'analisi ha poi usato la
stessa libreria di sviluppo selezionata esplicitamente per Release.

[Release](release.log) · [ASan/UBSan](verify-tests.log) · [ThreadSanitizer](races-tests.log) · [Pacchetto C++](verify-consumer.log) · [Analisi](analyze-build.log) · [Configurazione iniziale](analyze-sdk-configure.log) · [Documentazione](documentation.log) · [Doxygen](doxygen.log)

## Riproduzione

[Comandi](commands.txt) · [Sorgenti prima](prior-source-sha256.txt) · [Sorgenti candidato](candidate-source-sha256.txt) · [Impronte](SHA256SUMS)

## Archivio Git

Il commit Git `a03f246f72203c6cc6c4927af7786a3eb2045819` conserva tutti i file originali della campagna. Il manifesto originale permette di verificare i file estratti.
[Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/a03f246f72203c6cc6c4927af7786a3eb2045819/engineering/evidence/native-v3-inline-text-2026-12-15/SHA256SUMS)

| File originale | Contenuto |
| --- | --- |
| [`summary.csv`](https://github.com/gipidevdor/GlifiStore/blob/a03f246f72203c6cc6c4927af7786a3eb2045819/engineering/evidence/native-v3-inline-text-2026-12-15/summary.csv) | Tabella completa |
| [`raw.jsonl.gz`](https://github.com/gipidevdor/GlifiStore/blob/a03f246f72203c6cc6c4927af7786a3eb2045819/engineering/evidence/native-v3-inline-text-2026-12-15/raw.jsonl.gz) | 46 osservazioni originali |

Per leggere la tabella completa nella copia Git locale, esegui questo comando.
Sostituisci `summary.csv` con `raw.jsonl.gz` e passa l'output a `gzip -dc`
per leggere le osservazioni.

```sh
git show a03f246f72203c6cc6c4927af7786a3eb2045819:engineering/evidence/native-v3-inline-text-2026-12-15/summary.csv
```
