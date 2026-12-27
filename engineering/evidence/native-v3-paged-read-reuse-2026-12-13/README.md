# Riuso delle verifiche di lettura V3

Release nativa su Apple M4 arm64, macOS 27.2.1 (26B131), 16 GiB,
Apple Clang 21 e APFS interno. Il confronto appaiato usa
[`911bf5a`](https://github.com/gipidevdor/GlifiStore/commit/911bf5a97cd1f82f45d8d5760e9c5120e424402c)
e il candidato identificato dalla patch e dalle impronte dei sorgenti.
Le repliche alternano l'ordine e ciascun processo crea il proprio file.
I tempi sono di osservazioni native Release con oracoli esatti.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/summary.csv) · [Osservazioni TEXT](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/text.jsonl.gz) · [Osservazioni di scala](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/scale.jsonl.gz) · [Ambiente](environment.json)

## Chiave TEXT assente

Dopo un miss dell'indice, la prima ricerca verifica la directory V3 e può
conservare l'intervallo aperto tra le chiavi vive più vicine. Una ricerca
successiva sullo stesso snapshot interroga il proprio percorso nell'indice
e può riusare l'intervallo. Il riuso mantiene le quote di lettura e richiede
gli stessi limiti di visita e di byte. Una ricerca fuori dall'intervallo o
su un altro epoch ha bisogno della verifica ordinaria. La cache conserva
quattro intervalli e chiavi di confine fino a 64 byte.

| Righe × colonne | Operazione su file | Coppie | Prima | Candidato | Rapporto mediano appaiato |
| --- | --- | ---: | ---: | ---: | ---: |
| 1.000 × 2 | Chiave assente dopo la preparazione | 3 | 202,21 µs | 30,50 µs | 0,151 |
| 100.000 × 2 | Chiave assente dopo la preparazione | 7 | 15,79 ms | 30,92 µs | 0,00195 |
| 100.000 × 2 | Chiave presente | 7 | 53,38 µs | 53,04 µs | 0,993 |
| 100.000 × 2 | Intervallo di 16 righe nella sequenza completa | 7 | 17,40 ms | 19,42 ms | 1,118 |

La sonda legge una tabella con chiave TEXT singola. Verifica 64 valori
distinti prima di misurare 1.024 chiamate per caso puntuale e controlla
l'intero risultato a ogni chiamata. Le chiavi assenti della fixture sono
tutte oltre la chiave massima.
Ogni mediana di colonna riassume le mediane dei processi. Il rapporto
appaiato è la mediana dei singoli rapporti candidato/prima. La prima
verifica di assenza precede il campionamento per questo caso.

Il controllo isolato esegue soltanto l'intervallo, con lo stesso oracolo e
64 chiamate per processo. A 100.000 righe misura 17,92 → 17,70 ms,
con rapporto mediano appaiato 0,994. A 1.000 righe misura 212,46 → 210,27 µs,
con rapporto 0,990. Il rallentamento della sequenza completa non si ripete
quando entrambe le revisioni arrivano all'intervallo con la stessa preparazione.
[Tabella del controllo](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/range-control.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/range-control.jsonl.gz)

## Intervallo BIGINT alla prima lettura

Per il delta largo, il decoder inline controlla l'intera struttura e ogni
tag, poi usa il confronto sulla chiave per evitare la decodifica dei valori
delle righe escluse. Le righe selezionate conservano la decodifica completa.
L'ammissione richiede almeno otto colonne BIGINT e un intervallo firmato
chiuso fino a 128 chiavi. Le richieste di pagina, le quote e l'ordine
delle verifiche restano quelli del modello di lettura.

| Righe × colonne | Layout | Operazione | Prima | Candidato | Rapporto mediano appaiato |
| --- | --- | --- | ---: | ---: | ---: |
| 1.000 × 30 | Delta | Prima finestra | 303,38 µs | 347,25 µs | 1,005 |
| 100.000 × 30 | Consolidato | Prima finestra | 39,56 ms | 41,53 ms | 1,051 |
| 1.000.000 × 30 | Delta | Prima finestra | 185,84 ms | 175,89 ms | 0,948 |
| 1.000.000 × 30 | Delta | Finestra ripetuta | 56,17 µs | 56,08 µs | 1,015 |
| 1.000.000 × 30 | Delta | Picco RSS del processo | 16,36 MiB | 16,27 MiB | 0,994 |

La scala usa tre coppie per forma e controlla i risultati esatti di sei
query, il rollback, la riapertura e il ritiro del WAL. La finestra emette
128 righe. La prima chiamata parte dal checkpoint preparato. La cache del sistema operativo è condivisa
fra preparazione e query. Tre coppie danno un'indicazione preliminare
sul guadagno del delta largo. Il controllo consolidato usa lo stesso
percorso precedente e il picco RSS resta nello stesso ordine di grandezza.

## Contratto storico protetto

Il profilo seleziona i tre casi direttamente interessati, con la revisione
fissata `6b1420cd3731fa40292ab30163103155dc92fd9e`, la sonda originaria,
sette coppie per caso e la soglia 1,10. Gli oracoli esatti passano.
Tutti e tre i criteri di latenza restano fuori soglia.

| TEXT singolo su file, 100.000 righe | Revisione storica | Candidato | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: |
| Ricerca presente | 0,583 µs | 53,29 µs | 91,48 |
| Ricerca assente dopo la preparazione | 0,417 µs | 30,92 µs | 74,22 |
| Intervallo da 16 righe | 1,667 µs | 20,48 ms | 12.286,88 |

L'intervallo TEXT su file conserva la scansione della directory. La
verifica completa del catalogo controlla la corrispondenza tra le righe vive
e le chiavi dell'indice. L'apertura leggera e la SELECT paginata non
dispongono di una prova riutilizzabile di quella corrispondenza per la tabella
e l'epoch esatti, con le quote e l'ordine degli errori della SELECT.

[Decisioni](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-qualification.json) · [Tabella](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-summary-7.csv) · [Coppie](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-paired-7.jsonl) · [Provenienza](protected-provenance.json)

## Correttezza e riproduzione

I test di regressione attraversano i limiti esatti di pagine, byte e visite,
chiavi TEXT con zero incorporato, chiavi sui confini, due file con radici
numericamente coincidenti, snapshot ancora attivi e un indice con una riga omessa.
Il decoder selettivo controlla anche un tag malformato in una cella non
richiesta e confronta le celle delle righe selezionate.

Le suite complete hanno passato 89 test Release, 86 test ASan/UBSan e
24 test ThreadSanitizer. Il controllo del pacchetto installato è passato.
La prima analisi statica ha segnalato una lettura dopo lo spostamento
dell'oggetto opzionale nel test del cursore. Il test azzera ora
esplicitamente lo slot sorgente dopo il trasferimento. La correzione
riguarda il test. Il test corretto è passato sui tre profili e l'analisi
statica è passata su tutti i target nativi abilitati.

[Release](release-tests.log) · [ASan/UBSan](verify-tests.log) · [ThreadSanitizer](races-tests.log) · [Pacchetto C++](verify-consumer.log) · [Analisi](analyze-build.log) · [Primo esito dell'analisi](analyze-initial-build.log.gz)

[Cursore Release](release-focused-tests.log) · [Cursore ASan/UBSan](verify-focused-tests.log) · [Cursore ThreadSanitizer](races-focused-tests.log) · [Documentazione](documentation.log) · [Doxygen](doxygen.log)

[Modello del cursore](../../../docs/spec/models/v3-paged-table-read.md) · [Modello della finestra](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md) · [Riproduzione](commands.txt) · [Sorgenti](SOURCE_SHA256SUMS) · [Impronte](SHA256SUMS)

## Archivio Git

Il commit Git `ba427beead25c0a1d4327c762d71ba4eee844be4` conserva tutti i file originali della campagna. Il manifesto originale permette di verificare i file estratti.
[Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/SHA256SUMS)

| File originale | Contenuto |
| --- | --- |
| [`summary.csv`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/summary.csv) | Tabella completa |
| [`text.jsonl.gz`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/text.jsonl.gz) | Osservazioni TEXT |
| [`scale.jsonl.gz`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/scale.jsonl.gz) | Osservazioni di scala |
| [`range-control.csv`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/range-control.csv) | Tabella del controllo |
| [`range-control.jsonl.gz`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/range-control.jsonl.gz) | Osservazioni del controllo isolato |
| [`protected-qualification.json`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-qualification.json) | Decisioni del contratto protetto |
| [`protected-summary-7.csv`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-summary-7.csv) | Tabella del contratto protetto |
| [`protected-paired-7.jsonl`](https://github.com/gipidevdor/GlifiStore/blob/ba427beead25c0a1d4327c762d71ba4eee844be4/engineering/evidence/native-v3-paged-read-reuse-2026-12-13/protected-paired-7.jsonl) | Coppie del contratto protetto |

Per leggere la tabella completa nella copia Git locale, esegui questo comando
sostituendo `summary.csv` con il nome del risultato che ti serve.

```sh
git show ba427beead25c0a1d4327c762d71ba4eee844be4:engineering/evidence/native-v3-paged-read-reuse-2026-12-13/summary.csv
```
