# Revisione degli algoritmi V3

Misure Release su Apple M4 arm64, 16 GiB, macOS 27.2.1 (26B131), Apple
Clang 21.0.0 e APFS interno. La baseline riproduce esattamente il
[sorgente della revisione precedente](../native-v3-critical-review-local-2026-12-12/README.md)
tramite [la patch di ricostruzione](prior-source.patch) e il suo
[manifesto di impronte](PRIOR_SOURCE_SHA256SUMS).

## INSERT singolo con commit durevole

Tabella ROW esistente, chiave BIGINT strettamente crescente, 30 colonne.
Il caricamento iniziale è fuori dal timer. Mediane di cinque coppie per
dimensione, con ordine alternato. La latenza comprende l'INSERT, il commit
e il ritiro del WAL. La crescita indica la lunghezza logica aggiunta al
solo file principale. Il picco RSS include il caricamento iniziale.

| Righe esistenti | INSERT e commit prima → dopo, ms | Crescita del file prima → dopo | Picco RSS prima → dopo, MiB |
| ---: | ---: | ---: | ---: |
| 10.000 | 23,07 → 15,06 | 3,67 MiB → 144 KiB | 17,56 → 17,16 |
| 100.000 | 71,85 → 15,93 | 35,56 MiB → 144 KiB | 139,03 → 131,64 |
| 999.999 | 586,39 → 16,90 | 354,88 MiB → 176 KiB | 1.199,59 → 1.123,58 |

Ogni processo verifica lo snapshot precedente, il risultato pubblicato, il
conteggio e le 30 celle dei punti campionati alla riapertura, l'ordine della
coda e il WAL vuoto. La conferma dopo la riapertura avviene fuori dal timer.
La strategia copia i percorsi V3 di riga, indice e catalogo. Il modello
specifica il ripiego su pubblicazione ordinaria, i limiti e il costo delle
pagine trattenute. [Modello dell'INSERT](../../../docs/spec/models/v3-sql-point-append.md)

- [Mediane, minimi, massimi e rapporti appaiati](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/append-summary.csv)
- [30 osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/append-raw.jsonl.gz)
- [Host, toolchain e impronte degli eseguibili](append/environment.json)

## Caricamento, riapertura e memoria

Mediane di cinque processi per variante e configurazione. Il commit include
il ritiro del WAL. La riapertura V3 ricostruisce il catalogo SQL, mentre il
riferimento carica le pagine a richiesta. Il picco RSS comprende l'intero
processo, incluso l'eventuale consolidamento. Le frecce indicano il sorgente
precedente e il candidato finale.

| Righe × colonne | Motore e layout | Commit, ms | Riapertura, ms | Picco RSS, MiB |
| --- | --- | ---: | ---: | ---: |
| 10.000 × 30 | V3 delta | 23,73 → 23,24 | 3,41 → 2,91 | 14,25 → 13,72 |
| 10.000 × 30 | V3 consolidato | 24,28 → 22,77 | 3,05 → 2,71 | 15,33 → 15,38 |
| 10.000 × 30 | Riferimento SQL | 14,32 | 0,86 | 8,44 |
| 100.000 × 30 | V3 delta | 78,97 → 78,24 | 30,45 → 31,23 | 75,84 → 68,23 |
| 100.000 × 30 | V3 consolidato | 78,37 → 75,97 | 30,26 → 23,38 | 98,19 → 90,52 |
| 100.000 × 30 | Riferimento SQL | 32,10 | 1,05 | 11,52 |
| 1.000.000 × 30 | V3 delta | 664,92 → 591,55 | 344,83 → 320,20 | 688,34 → 612,06 |
| 1.000.000 × 30 | V3 consolidato | 618,68 → 600,08 | 275,50 → 243,81 | 916,94 → 840,62 |
| 1.000.000 × 30 | Riferimento SQL | 123,23 | 1,40 | 11,69 |

Il writer verifica l'ordine delle chiavi durante la scrittura delle righe
e costruisce l'indice BIGINT in gruppi limitati dalla pagina. L'oracolo
isolato ottiene file identici al writer precedente su 96 pagine, 3.527
righe e 2.844 chiavi. Il ripiego include chiavi in ordine inverso e valori
overflow. La riapertura SQL V3 usa lo scratch privato per controllare una
sola volta l'involucro della pagina riga, poi controlla proprietario,
schema e slot sugli stessi byte.
[Oracolo binario](index-oracle/byte-equivalence.log) ·
[Modello del writer](../../../docs/spec/models/v3-ordered-primary-index-build.md) ·
[Modello di riapertura](../../../docs/spec/models/v3-private-record-read.md)

## Letture a caldo e limiti

Sul milione consolidato la ricerca puntuale con proiezione delle 30 celle
passa da 1,67 a 1,46 µs. La somma con filtro passa da 126,25 a 101,08 µs
nelle mediane della campagna finale. Per la somma, tre coppie migliorano e
due peggiorano. Il candidato con il riuso esplicito del valore tra filtro
e SUM è stato scartato dopo aver misurato 184 µs contro 98 nella campagna
di screening. La serie finale usa il ciclo precedente. La nuova
proiezione puntuale preserva alias, ordine, limiti ed errori verificati.
Nella serie delta a 100.000 righe la riapertura passa da 30,45 a 31,23 ms
e la mediana della somma a caldo da 155,88 a 187,67 µs. Tre coppie della
somma peggiorano e due migliorano. Queste misure giustificano una verifica
mirata della variabilità a quella scala.

A un milione di righe il commit bulk V3 richiede da 4,8 a 4,9 volte il
tempo del riferimento. Il file principale occupa circa 355 MiB contro
89,72 MiB. Il catalogo V3 residente guida ancora il costo di apertura e
memoria. La scrittura incrementale adotta una nuova pagina di riga per
inserimento ammesso più le pagine degli antenati. La reclamazione delle
pagine, la scansione a richiesta e la perdita fisica di alimentazione
restano obblighi aperti.

Le osservazioni storiche e le sintesi CSV sono conservate nella revisione Git collegata.

Tutti e 75 i processi della serie larga hanno restituito il numero e
l'impronta esatti per conteggio, somma, gruppi, lookup, pagina e self-join.
La matrice comprende 30 processi V3 per sorgente e 15 del riferimento.
I dati conservano anche i carichi separati di UPDATE e rollback.

- [Mediane e intervalli di tempi, RSS e dimensioni](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/summary.csv)
- [Osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/raw.jsonl.gz)
- [Host, toolchain e impronte degli eseguibili](environment.json)
- [Manifesto del candidato accettato](SOURCE_SHA256SUMS)
- [Comandi di riproduzione](commands.txt)

Il profilo storico delle prestazioni si ferma prima dei test per
l'impronta incompatibile del benchmark RSS. I risultati si applicano ai
carichi, alle impostazioni e all'host misurati.
[Log della qualificazione](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-algorithm-review-local-2026-12-12/protected-profile.log)

## Verifica nativa

- 84 test Release, inclusi il confronto e i guasti I/O. [Log](release-tests.log)
- 81 test ASan/UBSan e verifica del pacchetto installato. [Log dei test](verify-tests.log) · [Log del pacchetto](verify-consumer.log)
- 19 test ThreadSanitizer. [Log](races-tests.log)
- L'INSERT incrementale passa tutti i 24 guasti I/O osservati. La riapertura restituisce l'intero stato precedente o l'intero successore, con il WAL ritirato. [Log](append-fault.log)
- Analisi statica di tutti i target nativi abilitati, inclusi benchmark, adattatori Metal e harness fuzz. [Log](analyze-build.log) · [Versione](analyze-tool-version.log)

[Impronte del report e dei dati conservati](SHA256SUMS)
