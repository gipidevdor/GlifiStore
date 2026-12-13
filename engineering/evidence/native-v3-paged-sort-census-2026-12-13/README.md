# Paginazione V3 di ordinamento e recupero spazio

Confronto nativo Release tra [`fad1603`](https://github.com/gipidevdor/GlifiStore/commit/fad16030db0bdb65acbe4ae63ac27bee4f439c65) e il candidato identificato dal manifesto dei sorgenti e dalle impronte degli archivi collegati. Host Apple M4 arm64, macOS 27.2.1, APFS interno e Apple Clang 21.0.0. [Impronte del candidato](SOURCE_SHA256SUMS) · [Ambiente e identità dei binari](environment.json)

## `ORDER BY BIGINT` con `FETCH`

Il prefisso residente della strategia compatta dei `SELECT` durevoli contiene al massimo 16.384 candidati. Superata la soglia, l’ordinamento usa record di tre celle in pagine temporanee a larghezza fissa e finestre di lettura e scrittura limitate. Nel caso filtrato contano le corrispondenze effettive. I record spostano insieme le chiavi e l’ordinale della riga, così la stessa libc++ qualificata visita le stesse coppie anche con pareggi. La proiezione finale legge soltanto la finestra richiesta. [Modello](../../../docs/spec/models/v3-paged-statement-results.md)

Le righe sotto riportano le mediane delle due revisioni. Il tempo della query include preparazione ed eventuale consumo delle pagine, dopo l’apertura. Il picco RSS è quello del processo alla fine della query. Le osservazioni usano processi nuovi, ordine appaiato alternato e gli stessi file in ciascuna coppia.

| Righe in ingresso | Carico | Tempo prima → dopo, ms | Picco RSS prima → dopo, MiB |
| ---: | --- | ---: | ---: |
| 256 | Senza filtro | 0,188 → 0,193 | 6,36 → 6,36 |
| 16.384 | Senza filtro | 74,13 → 73,36 | 6,98 → 7,03 |
| 16.385 | Senza filtro | 73,56 → 81,27 | 7,00 → 6,73 |
| 65.536 | Senza filtro | 289,62 → 324,05 | 8,09 → 6,72 |
| 65.536 | Filtro con 16.384 corrispondenze | 282,95 → 283,29 | 7,36 → 7,42 |
| 65.536 | Filtro con 16.385 corrispondenze | 284,08 → 290,36 | 7,77 → 7,44 |
| 65.536 | Una chiave | 287,76 → 312,59 | 8,09 → 6,69 |
| 100.000 | Senza filtro | 444,80 → 498,18 | 8,92 → 6,72 |
| 100.000 | Filtro con circa metà delle righe | 437,99 → 466,62 | 9,27 → 7,47 |
| 100.000 | Chiave nullable, percorso ordinario | 3.881,40 → 3.890,62 | 11,97 → 11,97 |

Sul caso senza filtro a 100.000 righe, la mediana dei rapporti appaiati indica un aumento del tempo del 12,5% e una riduzione del picco RSS del 24,7%. Il file di prova più grande occupa 12.222.464 byte. Le 252 osservazioni controllano le celle, gli ordinali e le finestre esatte. Gli oracoli separati verificano il primo errore anche su righe fuori dalla finestra e il limite di lavoro, che rifiuta l’ordinamento e ammette la variante con `OFFSET` esaustivo. [Campioni](https://github.com/gipidevdor/GlifiStore/blob/1b75825e7243ea8493a4c88719c7b9432eba7581/engineering/evidence/native-v3-paged-sort-census-2026-12-13/raw.jsonl) · [Tutti i casi e rapporti](https://github.com/gipidevdor/GlifiStore/blob/1b75825e7243ea8493a4c88719c7b9432eba7581/engineering/evidence/native-v3-paged-sort-census-2026-12-13/summary.json) · [Oracoli](oracle.json)

## Recupero dello spazio

Il censimento verifica lo stesso grafo e sceglie gli stessi indirizzi liberi in ordine crescente. Per i file grandi, divide gli indirizzi in bande, accumula le visite in finestre da 16 KiB e carica una bitmap di banda alla volta. Il solo censimento ha un tetto di 784 KiB di buffer e 16 MiB di scratch, oltre ai contatori fissi. [Modello](../../../docs/spec/models/v3-page-reclamation.md)

| Indirizzi fisici nell’estensione | Tempo prima → dopo, ms | Picco RSS prima → dopo, MiB |
| ---: | ---: | ---: |
| 1.024 | 14,02 → 14,96 | 5,42 → 5,41 |
| 16.777.216 | 14,92 → 13,98 | 7,48 → 5,59 |

Il secondo file ha un’estensione logica di circa 256 GiB con 64 KiB di blocchi allocati prima della prova e 96 KiB dopo. Il probe usa buchi APFS verificati e impone un limite all’allocazione fisica. Tutte le 28 osservazioni verificano il recupero del primo indirizzo libero, i byte del catalogo nello snapshot mantenuto, la riapertura e il WAL vuoto. Il tempo include la conferma durevole. [Campioni](https://github.com/gipidevdor/GlifiStore/blob/1b75825e7243ea8493a4c88719c7b9432eba7581/engineering/evidence/native-v3-paged-sort-census-2026-12-13/reclaim-raw.jsonl) · [Mediane e rapporti](https://github.com/gipidevdor/GlifiStore/blob/1b75825e7243ea8493a4c88719c7b9432eba7581/engineering/evidence/native-v3-paged-sort-census-2026-12-13/reclaim-summary.json)

## Verifica

Le prove native confrontano la sequenza dei confronti e la permutazione completa con record residenti, inclusi i pareggi e la prima coppia respinta per esaurimento del budget. Verificano inoltre finestre paginabili ai due lati della soglia, bande del censimento intrecciate, riferimenti ripetuti e una scrittura temporanea interrotta. [Release](release-tests.log)

Sono passati 89 test Release, 86 test AddressSanitizer e UndefinedBehaviorSanitizer, 24 test ThreadSanitizer e la verifica del pacchetto C++ installato. [Sanitizer](verify-tests.log) · [Concorrenza](races-tests.log) · [Pacchetto](verify-consumer.log)

Sono passate l’analisi statica di tutti i target nativi abilitati, la verifica della formattazione e la generazione della documentazione Doxygen. [Analisi](analyze-build.log) · [Versione](analyze-tool-version.log) · [Formattazione](format-check.log) · [Documentazione](doxygen.log)

Il profilo prestazionale storico resta inconclusivo per la dipendenza della sonda RSS dal codec ritirato. Le misure di questo rapporto sono circoscritte ai carichi registrati. [Esito storico](../native-v3-private-paging-local-2026-12-13/protected-rss-build.log)

[Riproduzione](commands.txt) · [Argomenti eseguiti](commands.jsonl) · [Impronte](SHA256SUMS)
