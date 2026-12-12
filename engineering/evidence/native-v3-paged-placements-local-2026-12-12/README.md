# Pagine V3 per risultati e transizioni di layout

Base di confronto [8067fa3](https://github.com/gipidevdor/GlifiStore/commit/8067fa3744911186378b336d0636e585a6d30914).

| Percorso | Proprietà verificata |
| --- | --- |
| Lettore di risultati | Usa un solo cursore sulle posizioni dei frame. Le ricerche ordinate BIGINT consegnano al lettore le righe ammesse, con la stessa sequenza, i valori e il conteggio della variante con risultato posseduto. |
| DELETE con filtro | Le tabelle senza chiave primaria possono convertire segmenti in record a righe. Le tabelle con chiave composta e tuple ordinate possono riusare i locator dei superstiti. |
| UPDATE a larghezza fissa | Una tabella con colonne BIGINT NOT NULL può sostituire i record da un segmento consolidato, conservando l'indice, gli identificatori di riga e le pagine delle righe intatte già in formato record. |
| Consolidamento esplicito | Il profilo opt-in con BIGINT NOT NULL e RowId densi usa gruppi temporanei verificati. La pubblicazione installa i segmenti insieme e verifica le tabelle osservate prima di accodare il WAL. |

[Risultati](../../../docs/spec/models/v3-paged-statement-results.md)
· [DELETE](../../../docs/spec/models/v3-paged-delete.md)
· [UPDATE](../../../docs/spec/models/v3-paged-update.md)
· [Consolidamento](../../../docs/spec/models/v3-paged-consolidation.md)

## Verifica su macOS arm64

La suite Release ha superato tutti gli 85 test. I casi mirati includono
la lettura dopo il rilascio del proprietario, la conservazione dei
locator, due tabelle consolidate insieme, un conflitto sulla stessa
tabella, una scrittura disgiunta e il replay del WAL dopo un errore
sul file principale. [Log Release](release-tests.log)

Il profilo ASan e UBSan ha superato tutti gli 82 test e il controllo del
consumatore C++ sul pacchetto installato. [Sanitizer](verify-tests.log)
· [Pacchetto](verify-consumer.log)

Il profilo ThreadSanitizer ha superato tutti i 20 test, compresi gli
interleaving di consolidamento. [ThreadSanitizer](races-tests.log)

Sono passate anche l'analisi statica di tutti i target abilitati, la
formattazione e la generazione del sito con l'API Doxygen.
[Analisi](analyze-build.log) · [Formattazione](format-check.log)
· [Documentazione](doxygen.log)

## Copertura ancora aperta

Restano residenti la preparazione delle modifiche al catalogo, gli
INSERT generali, lo stato di scrittura delle transazioni esplicite,
le coordinate di alcuni operatori relazionali e i percorsi di UPDATE,
DELETE e consolidamento fuori dai profili ammessi.
Le copie restituite dall'API con risultato posseduto sono parte del suo
contratto. La qualificazione necessaria per attivare il consolidamento
paginato per impostazione predefinita resta aperta.

## Riproduzione

[Comandi](commands.txt) · [Impronte del codice](SOURCE_SHA256SUMS)
· [Impronte delle evidenze](SHA256SUMS)
