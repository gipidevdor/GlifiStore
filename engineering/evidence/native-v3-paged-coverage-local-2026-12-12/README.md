# Copertura paginata V3 per SQL e manutenzione

Base di confronto [18377d7](https://github.com/gipidevdor/GlifiStore/commit/18377d7df13fb6530606fe1b92dd10a9bf8358b9).

| Percorso | Copertura |
| --- | --- |
| SELECT durevole | Sorgenti e intermedi per JOIN, LATERAL, tabelle derivate, sottoquery scalari, IN ed EXISTS. Le prove includono chiavi tipizzate, proiezioni, LIMIT tramite FETCH, finestre e snapshot fissati. |
| Risultato SQL | DISTINCT, chiavi di raggruppamento e ordinamento possono usare pagine private. C++ e CLI possono consumare blocchi di risultato con `QueryPages`. La query viene completata prima di consegnare il lettore. |
| DELETE autocommit | Cancellazioni integrali e filtri ammessi su tabelle a righe senza chiave. Il piano riusa le pagine delle righe superstiti. |
| UPDATE autocommit | Assegnazioni non chiave su righe ammesse `BIGINT NOT NULL`. Il piano conserva l'indice, i locator e le versioni delle righe intatte. |
| Recupero dello spazio interno | Manutenzione esplicita con verifica del grafo e della finestra degli snapshot. Il WAL ripete la prova al replay. Il writer denso consuma crediti di pagina prima di estendere il file. |

[Modello del risultato](../../../docs/spec/models/v3-paged-statement-results.md)
· [LATERAL e sottoquery](../../../docs/spec/models/v3-paged-joins.md)
· [DELETE](../../../docs/spec/models/v3-paged-delete.md)
· [UPDATE](../../../docs/spec/models/v3-paged-update.md)
· [Recupero delle pagine](../../../docs/spec/models/v3-page-reclamation.md)

## Verifiche e misure locali

Su macOS arm64, entrambi i layout hanno riaperto **1.000.000 di righe
per 30 colonne** con sei risultati esatti e un WAL vuoto. [Esiti](capacity-witness.jsonl)
· [Ambiente](environment.log)

Nel test del lettore, entrambe le forme hanno restituito le stesse
48.000 righe in ordine con 1 KiB di TEXT per riga. Due campioni per modalità
in processi separati. [Misure](query-pages-observations.log)

| API | Picco RSS | Tempo per leggere e verificare tutte le righe |
| --- | ---: | ---: |
| Risultato posseduto | 74,4 MiB | 0,15 s |
| Risultato a pagine | 7,5 MiB | 0,42 s |

Il join diagnostico usa due intervalli indipendenti di 16 chiavi. Ogni
riga della tabella riassume una prova per build e layout, con cinque
esecuzioni ripetute dopo la prima. La prima prova nella nuova versione
verifica l'ordine sullo snapshot, mentre le ripetizioni possono riusare
gli intervalli esatti.

| Layout | Prima, base | Prima, nuove pagine | Mediana ripetizioni, base | Mediana ripetizioni, nuove pagine |
| --- | ---: | ---: | ---: | ---: |
| Delta | 0,173 ms | 428,772 ms | 0,018 ms | 0,044 ms |
| Consolidato | 0,118 ms | 326,067 ms | 0,017 ms | 0,044 ms |

La verifica Release comprende 85 test, con oracoli su risultati, errori,
snapshot, riapertura e guasti del WAL. L'analisi statica completa e la
generazione della documentazione sono passate.
[Log Release](release-tests.log) · [Analisi](analyze-build.log)
· [Doxygen](doxygen.log)

Nel primo profilo con ASan e UBSan la riproducibilità ha segnalato una
differenza negli artefatti della grammatica. La generazione e la verifica
in un'area isolata hanno riprodotto il rapporto e tutti i 15.265 nodi IR.
La ripetizione del profilo ha superato 82 test e la verifica del pacchetto installato.
[Primo tentativo](verify-first-tests.log) · [Riproduzione](grammar-recheck.log)
· [Profilo completo](verify-tests.log) · [Pacchetto](verify-consumer.log)

La prima suite ThreadSanitizer ha raggiunto il limite di 60 secondi del
test generale. I casi paginati hanno il loro ingresso dedicato e
l'esecuzione generale evita di ripetere gli stessi casi. Il limite
resta di 60 secondi. La ripetizione ha superato tutti i 20 test.
[Primo tentativo](races-first-tests.log) · [Profilo completo](races-tests.log)

## Copertura ancora aperta

Lo stato privato delle transazioni esplicite e gli INSERT generali usano
ancora proprietari residenti. Gli UPDATE generali su tipi e segmenti
misti, le cancellazioni selettive su tutti i tipi di chiave e la
preparazione generale del consolidamento richiedono ancora percorsi
paginati. Il riuso fisico è una manutenzione esplicita con budget e
salvaguardie per gli snapshot. La qualificazione su perdita di
alimentazione resta aperta.

Il profilo prestazionale storico si ferma sul controllo dell'impronta
del benchmark RSS. [Log](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-paged-coverage-local-2026-12-12/protected-profile.log)

[Comandi](commands.txt) · [Impronte del codice](SOURCE_SHA256SUMS)
· [Impronte delle evidenze](SHA256SUMS)
