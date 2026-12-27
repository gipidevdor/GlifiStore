# Paginazione V3 di scritture e intermedi SQL

Verifica locale su macOS arm64, Apple M4, C++23 e filesystem APFS.
La base del confronto è [3bb1ebd](https://github.com/gipidevdor/GlifiStore/commit/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1).

I modelli descrivono i contratti per [staging WAL](../../../docs/spec/models/v3-private-commit-staging.md),
[riuso dei RootSet](../../../docs/spec/models/v3-root-set-retirement.md),
[join](../../../docs/spec/models/v3-paged-joins.md) e
[ordinamento delle proiezioni](../../../docs/spec/models/v3-private-sql-rows.md).

## Percorsi verificati

- Le scritture ampie accumulano al massimo 256 immagini di pagina nel
  prefisso residente, poi lo trasferiscono in un file privato. Le prove
  esercitano quota, ordine e byte esatti del WAL, scrittura parziale dello
  staging e recupero dopo il completamento del WAL.
- Il riuso del RootSet precedente è subordinato all'epoca e ai pin.
  Le prove controllano il vecchio snapshot, la nascita del nuovo riferimento,
  il riuso a estensione stabile, l'immagine parziale e il recupero con
  pubblicazione interrotta tra le ancore.
- I join nominati mantengono un prefisso residente limitato e paginano
  gli intermedi più grandi. Le prove differenziali coprono le forme
  INNER, LEFT, RIGHT, FULL e CROSS, le condizioni ON, USING e NATURAL,
  gli snapshot fissati, il consolidamento, le chiavi duplicate e NULL,
  e i primi errori.
- Con ORDER BY sulle proiezioni larghe, le colonne estranee al confronto
  vengono lette dal file privato solo per la finestra restituita. Le prove
  controllano i pareggi, NULL, TEXT con byte zero, scala DECIMAL, REAL
  con zero negativo e la precedenza degli errori dopo lo staging.

## Capienza e costo dello staging

Due coppie a ordine alternato per ciascun layout e dimensione, a partire
da build Release della base e di questa revisione. A 10.000 e 1.000.000
di righe per 30 colonne, ogni riapertura ha verificato sei risultati SQL
esatti e un WAL vuoto. [Esiti e impronte](scale-witness.jsonl)

Le mediane diagnostiche riportano il picco RSS dell'intero processo e la latenza del
commit di caricamento. Nel layout consolidato il picco RSS comprende anche
il consolidamento. [Ambiente](environment.log)

| Righe | Layout | RSS base | RSS con staging | Commit base | Commit con staging |
|---:|:---|---:|---:|---:|---:|
| 10.000 | Delta | 13,93 MiB | 14,06 MiB | 22,06 ms | 21,88 ms |
| 10.000 | Consolidato | 27,47 MiB | 23,47 MiB | 22,35 ms | 22,59 ms |
| 1.000.000 | Delta | 612,33 MiB | 261,52 MiB | 541,07 ms | 1.022,99 ms |
| 1.000.000 | Consolidato | 1.466,45 MiB | 493,74 MiB | 533,56 ms | 942,34 ms |

La qualificazione prestazionale storica si ferma sul controllo
dell'impronta del benchmark RSS. [Log](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-paged-staging-local-2026-12-12/protected-profile.log)

## Verifica nativa

- 85 test Release. [Log](release-tests.log)
- 82 test con AddressSanitizer e UndefinedBehaviorSanitizer, più la
  prova del pacchetto installato. [Test](verify-tests.log) · [Pacchetto](verify-consumer.log)
- 20 test con ThreadSanitizer. [Log](races-tests.log)
- Analisi statica sui target abilitati. Il test che verifica lo stato
  chiuso dopo un trasferimento di proprietà esplicita la sua eccezione
  alle due regole di uso dopo il move. Le prove native di storage e guasto
  sono state ripetute dopo questa annotazione. [Primo passaggio](analyze-initial.log)
  · [Completamento](analyze-build.log) · [Ripetizione](storage-recheck.log)
- Generazione del sito con Doxygen e controllo del formatter.
  [Doxygen](doxygen.log) · [Formattazione](format-check.log)

## Limiti aperti

LATERAL, tabelle derivate e sottoquery mantengono percorsi residenti.
Le chiavi della sort, il GROUP BY generale, DISTINCT e i risultati
posseduti dall'API mantengono i limiti esistenti. Il riuso corrente
riguarda il RootSet immediatamente precedente. Il recupero generale
delle pagine dati e la qualificazione rispetto a perdita di alimentazione
restano aperti.

[Comandi di riproduzione](commands.txt) · [Sorgenti verificati](SOURCE_SHA256SUMS)
· [Impronte del report e dei log](SHA256SUMS)
