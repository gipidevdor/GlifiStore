# Verifica nativa della paginazione SQL V3

Il file V3 conserva un proprietario per la radice corrente e mantiene
leggibili le generazioni trattenute dalle transazioni. L'acquisizione
SQL della radice usa la pubblicazione immutabile. Il writer prepara
l'epoca successiva prima di armare il WAL. La lettura delle pagine resta
serializzata sul proprietario del file.
[ADR 0053](../../../docs/adr/0053-v3-file-root-ownership.md)
· [ADR 0055](../../../docs/adr/0055-durable-paged-sql-snapshots.md)

Le letture ammesse usano le pagine anche dopo un commit o una lettura
residente. Un operatore residente può recuperare i soli input nominati
dalla query. I test confrontano il risultato e il primo errore con il
percorso ordinario, verificano il budget cumulativo di una rilettura e
controllano la visibilità dopo pubblicazione, rollback e riapertura.
Le proiezioni ripetute di `SUM` su una colonna BIGINT riusano il primo
risultato verificato per il gruppo. Il test copre il limite esatto di
lavoro e la precedenza dell'overflow su un'altra colonna.

Il consolidamento ammesso per schemi `BIGINT` scrive segmenti V3 con
bitmap NULL, directory e blocchi di colonna. I test verificano il
prefisso colonnare, il delta su pagine riga, la proiezione e la
validazione di identità e versione. Un aggiornamento puntuale non chiave
mantiene il segmento e installa un record più recente per una posizione
della directory. Il fixture da 10.000 colonne conserva il limite di
3 MiB usando pagine riga quando il piano colonnare supera il limite di
costo.
[ADR 0054](../../../docs/adr/0054-v3-durable-bigint-segments.md)

Gli operatori relazionali generali, gli intermedi su disco, la
preparazione paginata delle scritture generali e il riuso automatico
dello spazio restano obiettivi aperti.

## Evidenza locale

- 85 test Release, 82 ASan/UBSan e 20 ThreadSanitizer passati. Le prove
  di paginazione hanno un ingresso dedicato in tutti i profili con lo
  stesso limite di 60 secondi per processo. [Release](release-tests.log) ·
  [ASan/UBSan](verify-tests.log) · [ThreadSanitizer](races-tests.log)
- Prova del pacchetto installato. [Log](verify-consumer.log)
- 24 punti di guasto WAL verificati su un aggiornamento puntuale di un segmento. I test confrontano valori, directory, manifest e indice del vecchio stato o del nuovo. [Log](writer-fault.log)
- 1.000.000 di righe per 30 colonne nei layout delta e consolidato. Sei risultati SQL esatti per layout e WAL vuoto alla riapertura. [Esito della prova](scale-witness.log)
- Generazione Doxygen e formattazione nativa passate. [Doxygen](doxygen.log) · [Formattazione](format-check.log)
- Analisi statica di tutti i target nativi abilitati, inclusi benchmark,
  adattatori Metal e harness fuzz. La ripetizione completa i target
  rimasti dopo la correzione del test di recupero. [Prima verifica](analyze-initial.log) ·
  [Verifica completata](analyze-build.log) · [Versione](analyze-tool-version.log) ·
  [Ripetizione del test di recupero](writer-fault-analysis-build.log)

La qualificazione prestazionale storica si ferma prima dei test per
l'impronta incompatibile del benchmark RSS.
[Log della qualificazione](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-durable-page-execution-local-2026-12-12/protected-profile.log)

[Sorgenti verificati](SOURCE_SHA256SUMS) · [Comandi di riproduzione](commands.txt)
· [Impronte del report e dei log](SHA256SUMS)
