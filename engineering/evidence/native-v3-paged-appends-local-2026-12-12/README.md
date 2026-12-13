# INSERT e CREATE TABLE durevoli a pagine

Base di confronto [63c8411](https://github.com/gipidevdor/GlifiStore/commit/63c8411f8d7a45d85b4f17d1d92c4c211926e0df).

| Percorso | Proprietà |
| --- | --- |
| `INSERT` autocommit senza chiave | Il pager prepara i valori in ordine SQL. Un inserimento singolo con destinazioni compatibili copia il ramo destro della directory. I batch scrivono le nuove righe e mantengono gli indirizzi delle righe esistenti, anche dopo il consolidamento. |
| `CREATE TABLE` autocommit | La pubblicazione conserva i descrittori esistenti, assegna un solo `TableId` e lascia allo snapshot precedente lo schema originale. Sono ammessi anche gli schemi con chiave composta. |
| Contabilità | Il totale di righe, celle e byte canonici è verificato dalle pagine. I prefissi cumulativi conservano la precedenza dei limiti e si aggiornano dopo la conferma del WAL. |
| Intermedi SQL indicizzati | Gli offset oltre il prefisso residente usano pagine private con checksum e finestre di lettura limitate. Il lettore dei risultati in avanti usa la propria posizione sequenziale. |

[INSERT](../../../docs/spec/models/v3-paged-insert.md)
· [CREATE TABLE](../../../docs/spec/models/v3-paged-create.md)
· [Contabilità](../../../docs/spec/models/v3-paged-catalog-accounting.md)
· [Intermedi](../../../docs/spec/models/v3-private-sql-rows.md)

## Verifica su macOS arm64

La suite Release ha superato tutti gli 85 test. I casi mirati includono
la conservazione dei riferimenti di riga e tabella, un lettore su
snapshot precedente, gli errori SQL dopo lo staging dei primi valori,
un errore I/O durante lo staging e il replay del WAL dopo un errore sul
file principale. [Log Release](release-tests.log)

Il profilo ASan e UBSan ha superato tutti gli 82 test e la verifica C++
del pacchetto installato. [Sanitizer](verify-tests.log)
· [Pacchetto](verify-consumer.log)

Il profilo ThreadSanitizer ha superato tutti i 20 test.
[ThreadSanitizer](races-tests.log)

Sono passate anche l'analisi statica di tutti i target abilitati, la
formattazione e la generazione della documentazione Doxygen.
[Analisi](analyze-build.log) · [Formattazione](format-check.log)
· [Documentazione](doxygen.log)

Il profilo prestazionale protetto si ferma sul controllo dell'impronta
del benchmark RSS. [Controllo](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-paged-appends-local-2026-12-12/protected-profile.log)

## Misura diagnostica degli inserimenti

Quattro coppie alternate per dimensione, con fixture identiche per ogni
processo. Ogni prova riapre una tabella senza chiave di otto colonne
BIGINT, esegue due INSERT singoli e verifica successivamente valori,
ordine e conteggio in un processo separato.

| Righe iniziali | Primo INSERT prima → ora | Secondo INSERT prima → ora | Picco RSS prima → ora |
| ---: | ---: | ---: | ---: |
| 10.000 | 19,88 → 18,85 ms | 17,46 → 14,95 ms | 8,25 → 6,56 MiB |
| 100.000 | 77,93 → 42,30 ms | 65,99 → 14,46 ms | 16,59 → 6,59 MiB |

[Dati riproducibili](keyless-append/README.md)

## Copertura ancora aperta

Restano residenti gli INSERT con chiave, lo stato privato delle transazioni
esplicite e parte degli indici e delle coordinate degli operatori. Il percorso
ordinario mantiene la precedenza dei diagnostici quando il catalogo precedente
richiede una prova che la scansione paginata corrente non può fornire.

## Riproduzione

[Comandi](commands.txt) · [Impronte del codice](SOURCE_SHA256SUMS)
· [Impronte delle evidenze](SHA256SUMS)
