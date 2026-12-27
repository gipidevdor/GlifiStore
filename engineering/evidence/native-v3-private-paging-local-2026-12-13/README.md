# Paginazione delle transazioni e degli operatori V3

La revisione estende
la paginazione al ciclo di scrittura di un database V3 su file. Le modifiche di
una transazione esplicita sono consultabili dalle sue query, anche attraverso
JOIN, LATERAL e sottoquery. Una pubblicazione verifica le dipendenze sul root
corrente e conferma tutte le tabelle coinvolte mediante un solo WAL.
[Implementazione 990eb55](https://github.com/gipidevdor/GlifiStore/commit/990eb55ed1cce149a6e35a098e4d924145d344b8)

| Percorso | Verifica |
| --- | --- |
| Scritture private | INSERT con chiavi ordinate e non ordinate, UPDATE, DELETE, errori di preparazione, rollback e uguaglianza dei RowId superstiti |
| Commit e recovery | Tabelle nuove e già esistenti, conflitti, merge di scritture disgiunte, snapshot precedenti, contabilità del root corrente e ripresa del WAL |
| Consolidamento | Prefissi BIGINT in colonne, righe con valori misti, overflow di testo e compatibilità dei riferimenti con gli snapshot precedenti |
| Operatori SQL | Offset e permutazioni di ORDER BY, DISTINCT, GROUP BY, JOIN e ranking. Le prove confrontano anche la sequenza dei confronti e i casi di ripiego su heapsort |

[Transazioni](../../../docs/spec/models/v3-private-paged-sql.md)
· [Pubblicazione](../../../docs/spec/models/v3-streamed-table-replacement.md)
· [Risultati](../../../docs/spec/models/v3-paged-statement-results.md)
· [Raggruppamento](../../../docs/spec/models/v3-paged-grouping.md)

## Verifica nativa

Sono passati 89 test Release, 86 test con AddressSanitizer e
UndefinedBehaviorSanitizer e il test del pacchetto C++ installato.
[Release](release-tests.log) · [Sanitizer](verify-tests.log)
· [Pacchetto](verify-consumer.log) · [Ambiente](environment.log)

Sono passate anche tutte le 24 prove con ThreadSanitizer in più esecuzioni.
Il primo passaggio ha raggiunto il limite cumulativo. Le riprese hanno
completato i casi rimanenti. Le fixture di ranking e consolidamento
attraversano ancora più pagine e rispettano il limite per singola prova.
La suite seriale dispone ora di un tempo complessivo proporzionato ai casi
aggiunti. [Esiti unici](races-passed.log)

Sono passate l'analisi statica di tutti i target abilitati, la verifica
della formattazione e la generazione del sito con Doxygen.
[Analisi](analyze-build.log) · [Formattazione](format-check.log)
· [Documentazione](doxygen.log)

## Capacità verificata

La stessa prova crea una singola tabella con 1.000.000 di righe e 30 colonne.
Confronta letture puntuali e conteggi, verifica la visibilità di un UPDATE
privato e il suo rollback, controlla il rifiuto della riga 1.000.001 e riapre il
file. Entrambi i layout producono oracoli identici e lasciano il WAL vuoto.

| Layout | Righe confermate | Colonne | Picco RSS osservato | File principale |
| --- | ---: | ---: | ---: | ---: |
| Senza consolidamento | 1.000.000 | 30 | 15,8 MiB | 355,0 MiB |
| Dopo consolidamento | 1.000.000 | 30 | 18,7 MiB | 743,9 MiB |

Il file consolidato include le nuove pagine e le pagine del predecessore.
La prova esercita la correttezza e la capacità su macOS ARM64. Il picco
RSS è quello del singolo processo durante la prova.
[Oracoli e occupazione](capacity.log)

## Profilo prestazionale protetto

L'input RSS storico è stato recuperato dalla revisione fissata dal
profilo e verificato tramite la sua impronta. La qualifica completa è
inconclusiva perché quella prova richiama `encode_catalog`, il
serializzatore precedente già assente nella base V3.
[Impronta](protected-inputs.log) · [Esito](protected-qualification.json)
· [Diagnostica del compilatore](protected-rss-build.log)

Due coppie complete del caso puntuale TEXT su file mettono a confronto
la base storica del profilo e il candidato. Il caso con corrispondenza
riporta 0,58–1,13 µs sulla base storica e 20,95–21,23 ms sul candidato.
Le coppie raccolte documentano una diagnosi parziale.
[Osservazioni](protected-read-pairs.jsonl) · [Provenienza](protected-provenance.json)

Una misura diagnostica da 100.000 righe confronta anche il candidato con
la precedente revisione V3. La lettura puntuale TEXT impiegava già 17,78 ms
su quella revisione. Nelle scritture, lo staging paginato riduce il picco
RSS e aumenta il tempo di preparazione e commit.

| Chiave | INSERT precedente → attuale | UPDATE precedente → attuale | DELETE precedente → attuale | Picco RSS precedente → attuale |
| --- | ---: | ---: | ---: | ---: |
| TEXT singola | 77 → 741 ms | 71 → 751 ms | 70 → 752 ms | 36,5 → 22,5 MiB |
| TEXT composta | 69 → 626 ms | 65 → 643 ms | 65 → 647 ms | 37,5 → 28,5 MiB |

[Diagnostica V3](v3-peer-observations.jsonl)

## Ambito

L'API che restituisce tutte le righe trasferisce un risultato residente.
Il lettore a pagine consegna batch con limiti di righe e byte. Le strategie
degli intermedi dipendenti dall'ordine dei confronti sono abilitate nel profilo
nativo qualificato. Gli altri profili usano gli algoritmi ordinari per quelle
operazioni. I limiti SQL ammessi continuano ad applicarsi anche al lettore a
pagine.

[Comandi](commands.txt) · [Impronte del sorgente](SOURCE_SHA256SUMS)
· [Impronte delle evidenze](SHA256SUMS)
