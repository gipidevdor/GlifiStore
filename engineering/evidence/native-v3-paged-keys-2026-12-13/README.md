# Paginazione V3 delle chiavi primarie

Confronto nativo Release tra [`d939b8f`](https://github.com/gipidevdor/GlifiStore/commit/d939b8f53f7ac27f96dacf061f95ae361f2e1c5e) e [`c646ef3`](https://github.com/gipidevdor/GlifiStore/commit/c646ef3a385bbe02a8b530c12a4b8a5999752a55) su Apple M4 arm64, macOS 27.2.1, APFS interno e Apple Clang 21.0.0.

- Un `DELETE` puntuale su una riga inline con chiave TEXT può copiare i soli percorsi cambiati della directory, dell’indice e del catalogo. Le foglie che richiedono ribilanciamento, le chiavi esterne sulle pagine raggiunte e i separatori che superano lo spazio disponibile seguono la riscrittura paginata generale. La valutazione SQL continua a verificare le righe in ordine di RowId. [Modello](../../../docs/spec/models/v3-primary-row-erasure.md)
- La verifica di una chiave composta in ordine crescente avviene durante la scansione che misura il catalogo. Con un’inversione si rileggono e verificano le righe intere, conservando nel file temporaneo soltanto le colonne della chiave. [Modello](../../../docs/spec/models/v3-paged-catalog-accounting.md)
- Una ricerca puntuale riusa lo schema e il descrittore già verificati per lo snapshot. Mantiene gli addebiti del budget di lettura. Se la chiave manca, la directory conferma l’assenza. [Modello](../../../docs/spec/models/v3-paged-table-read.md)

## Misure appaiate

Cinque coppie a 256 righe e sette a 16.384 righe per caso, con ordine alternato, processi distinti e un partecipante. Ogni coppia parte dallo stesso file. Tutte le 120 osservazioni verificano i risultati e rileggono esattamente il contenuto atteso, con WAL vuoto. Le colonne riportano le mediane delle due revisioni. L’apertura viene misurata a parte. Il picco RSS include il processo fino al termine dell’operazione, prima degli oracoli successivi.

| Righe | Operazione | Tempo prima → dopo, ms | Picco RSS prima → dopo, MiB | Pagine aggiunte prima → dopo |
| ---: | --- | ---: | ---: | ---: |
| 256 | TEXT presente | 0,136 → 0,124 | 6,09 → 6,11 | 0 → 0 |
| 256 | TEXT assente | 0,187 → 0,164 | 6,09 → 6,11 | 0 → 0 |
| 256 | `DELETE` TEXT durevole | 17,87 → 18,86 | 6,83 → 6,72 | 8 → 6 |
| 256 | Prima scrittura, chiave composta in ordine | 1,94 → 0,84 | 6,34 → 6,30 | 0 → 0 |
| 256 | Prima scrittura, chiave composta con inversione | 2,99 → 2,48 | 6,44 → 6,47 | 0 → 0 |
| 16.384 | TEXT presente | 0,155 → 0,147 | 6,06 → 6,08 | 0 → 0 |
| 16.384 | TEXT assente | 3,54 → 3,60 | 6,08 → 6,08 | 0 → 0 |
| 16.384 | `DELETE` TEXT durevole | 342,99 → 328,97 | 13,16 → 6,95 | 146 → 8 |
| 16.384 | Prima scrittura, chiave composta in ordine | 52,10 → 15,07 | 6,44 → 6,33 | 0 → 0 |
| 16.384 | Prima scrittura, chiave composta con inversione | 79,58 → 58,04 | 6,63 → 6,67 | 0 → 0 |

Il `DELETE` misura `execute` fino alla conferma durevole. La tabella TEXT ha tre colonne. La prima scrittura di una transazione esplicita aggiorna una tabella distinta, così il tempo include la verifica iniziale del catalogo. La tabella con chiave `(TEXT, BIGINT)` ha 30 colonne. La variante invertita scambia due tuple adiacenti a metà della sequenza. Dopo l’UPDATE, rollback e riapertura confermano i valori originali e il digest del file. La mediana dei rapporti appaiati per la ricerca TEXT presente a 256 righe è 1,010. Le differenze di pochi microsecondi e i tempi di apertura variano tra coppie.

[Campioni archiviati](https://github.com/gipidevdor/GlifiStore/blob/fad16030db0bdb65acbe4ae63ac27bee4f439c65/engineering/evidence/native-v3-paged-keys-2026-12-13/raw.jsonl) ·
[Mediane, intervalli e rapporti archiviati](https://github.com/gipidevdor/GlifiStore/blob/fad16030db0bdb65acbe4ae63ac27bee4f439c65/engineering/evidence/native-v3-paged-keys-2026-12-13/summary.json) ·
[Ambiente e impronte](environment.json) · [Argomenti eseguiti](commands.jsonl) · [Riproduzione](commands.txt)

## Verifica di correttezza e capacità

I test verificano il tombstone e lo snapshot precedente, il riuso dei riferimenti delle righe vicine, il fallback per foglie e chiavi esterne, i risultati a ogni soglia del budget di lettura e la precedenza di una pagina malformata rispetto all’errore di chiave composta duplicata. Sono passati 89 test Release. [Risultati](release-tests.log)

Sono passati 86 test AddressSanitizer e UndefinedBehaviorSanitizer, 24 test ThreadSanitizer e la verifica del pacchetto C++ installato. [Sanitizer](verify-tests.log) · [Concorrenza](races-tests.log) · [Pacchetto](verify-consumer.log)

Sono passate l’analisi statica di tutti i target nativi abilitati, la verifica della formattazione e la generazione della documentazione Doxygen. [Analisi](analyze-build.log) · [Toolchain di analisi](analyze-tool-version.log) · [Formattazione](format-check.log) · [Documentazione](doxygen.log)

Entrambi i layout hanno salvato e riaperto 1.000.000 di righe per 30 colonne. Il conteggio e la ricerca puntuale hanno le stesse impronte nei due layout. Il rollback ha conservato i dati e l’inserimento della riga successiva è stato rifiutato. Il picco RSS del driver è 16,00 MiB in delta e 18,64 MiB dopo il consolidamento. [Prova di capacità](capacity.log)

La qualificazione prestazionale storica resta inconclusiva per la dipendenza della sonda RSS dal codec ritirato. Il confronto qui riguarda i due sorgenti e i carichi registrati. [Esito della qualificazione storica](../native-v3-private-paging-local-2026-12-13/protected-rss-build.log)

[Sorgenti modificati](SOURCE_SHA256SUMS) · [Impronte delle evidenze](SHA256SUMS)
