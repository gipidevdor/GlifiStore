# Confronto nativo con il motore di riferimento

Build Release C++23 di GlifiStore al commit
`ce72acc1d0994b3f7e55ce8a45ad0bd1972ee940` e libreria di riferimento
Homebrew 3.54.1. Apple M4 arm64, 16 GiB, macOS 27.2.1 (26B131),
Apple Clang 21.0.0, SDK 27.2 e APFS su SSD interno. Le popolazioni
ordinarie usano un partecipante per motore. I dati grezzi riportano
la configurazione effettiva, con nove coppie per scenario e tre
serie per gli UPDATE puntuali in memoria.
[Ambiente](environment-before.log) [Identità sorgente](SOURCE_SHA256SUMS)
[Compilazione](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-reference-complete-local-2026-12-01/compile-commands.json) [Riproduzione](reproduction.txt)

## INSERT, aggregazione e UPDATE

Le celle riportano le mediane GlifiStore / riferimento. Le tabelle
per INSERT e aggregazione hanno due BIGINT non nulli e nessun indice.
Ogni transazione di caricamento usa batch fino a 128 righe e include
una preparazione per chiamata. La query verifica un COUNT e due SUM
su un archivio già aperto.

| Righe | INSERT memoria, ms | INSERT file, ms | Aggregazione memoria, µs | Aggregazione file, µs |
| ---: | ---: | ---: | ---: | ---: |
| 1.000 | 0,208 / 0,264 | 14,893 / 11,972 | 4,04 / 51,75 | 17,38 / 197,08 |
| 10.000 | 1,769 / 2,670 | 16,875 / 15,034 | 11,08 / 453,96 | 34,33 / 522,33 |
| 50.000 | 9,260 / 13,398 | 24,935 / 28,945 | 44,38 / 2233,50 | 46,79 / 2244,58 |
| 100.000 | 18,683 / 27,023 | 34,980 / 45,975 | 82,75 / 4514,67 | 83,54 / 4377,62 |

Gli UPDATE puntuali usano la chiave primaria intera. Il totale somma
BEGIN, UPDATE e commit per ciascun campione. Su file include anche
il ritiro del WAL su entrambi i motori.

| Righe | UPDATE puntuale memoria, µs | UPDATE puntuale file, ms |
| ---: | ---: | ---: |
| 1.000 | 3,875 / 3,667 | 14,991 / 11,021 |
| 10.000 | 4,000 / 4,042 | 15,002 / 11,048 |
| 50.000 | 7,750 / 4,500 | 14,996 / 11,061 |
| 100.000 | 9,125 / 4,874 | 15,003 / 11,039 |

Il riferimento su file conferma WAL, sincronizzazione FULL, fullfsync
e checkpoint_fullfsync attivi e autocheckpoint disabilitato. Raggiunge
il ritiro del WAL con TRUNCATE. GlifiStore lo include nel commit e
richiede F_FULLFSYNC su Darwin. I tempi riguardano il percorso osservato.
La durata del solo commit su file ha confini diversi. La durabilità
fisica a perdita di alimentazione richiede qualificazione separata.
[Campioni](https://github.com/gipidevdor/GlifiStore/tree/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/raw/paired) [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/summary.json)

Il controllo di riuso INSERT comprende BEGIN, la preparazione e
finalizzazione di al massimo due forme di batch, binding, reset e
COMMIT. Dodici triple bilanciate per ciascuna dimensione verificano
ogni riga e gli aggregati. Tempi in millisecondi.

| Righe | GlifiStore | Riferimento, nuova preparazione | Riferimento, riuso |
| ---: | ---: | ---: | ---: |
| 1.000 | 0,265 | 0,312 | 0,157 |
| 100.000 | 17,578 | 27,187 | 10,096 |

[Dati e controllo](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/prepared/prepared-insert-summary.csv) [Riproduzione](prepared/reproduction.txt)

## Letture a caldo

La tabella delle letture puntuali e del range ha una chiave primaria intera.
Il conteggio filtrato e il top 16 usano la tabella senza indici.
Entrambi gli adattatori costruiscono un risultato posseduto. Le colonne
del riferimento distinguono nuova preparazione per chiamata e binding,
esecuzione e reset a partire da un’istruzione già preparata.
Il piano osservato nel riferimento usa la ricerca per rowid nei due
carichi a chiave e una scansione nei due carichi senza indice.
[Piano osservato](reference-query-plan.log)

### Memoria, 1.000 righe

| Query | GlifiStore, µs | Riferimento, µs | Riferimento con riuso, µs |
| --- | ---: | ---: | ---: |
| Chiave presente | 0,959 | 1,515 | 0,394 |
| Chiave assente | 0,823 | 1,346 | 0,265 |
| Range ordinato, 16 righe | 41,004 | 4,148 | 2,025 |
| COUNT (BIGINT) filtrato | 1,229 | 30,840 | 29,030 |
| Top 16 su tabella senza indice | 127,370 | 174,112 | 170,953 |

### File già aperto, 1.000 righe

| Query | GlifiStore, µs | Riferimento, µs | Riferimento con riuso, µs |
| --- | ---: | ---: | ---: |
| Chiave presente | 6,669 | 2,801 | 1,553 |
| Chiave assente | 6,503 | 2,658 | 1,384 |
| Range ordinato, 16 righe | 45,237 | 5,493 | 3,380 |
| COUNT (BIGINT) filtrato | 1,358 | 32,232 | 30,359 |
| Top 16 su tabella senza indice | 127,620 | 176,578 | 173,893 |

### Memoria, 100.000 righe

| Query | GlifiStore, µs | Riferimento, µs | Riferimento con riuso, µs |
| --- | ---: | ---: | ---: |
| Chiave presente | 0,919 | 1,542 | 0,410 |
| Chiave assente | 0,818 | 1,349 | 0,269 |
| Range ordinato, 16 righe | 4930,988 | 4,241 | 2,069 |
| COUNT (BIGINT) filtrato | 33,956 | 2928,383 | 2924,399 |
| Top 16 su tabella senza indice | 27606,068 | 4416,615 | 4470,516 |

### File già aperto, 100.000 righe

| Query | GlifiStore, µs | Riferimento, µs | Riferimento con riuso, µs |
| --- | ---: | ---: | ---: |
| Chiave presente | 504,183 | 2,812 | 1,560 |
| Chiave assente | 502,327 | 2,605 | 1,387 |
| Range ordinato, 16 righe | 4785,796 | 5,526 | 3,223 |
| COUNT (BIGINT) filtrato | 33,419 | 2950,914 | 2947,358 |
| Top 16 su tabella senza indice | 27356,367 | 4475,888 | 4466,586 |

Nel controllo separato in memoria su 100.000 righe, il conteggio
filtrato passa da 33,40 a 16,53 µs
quando GlifiStore passa da un partecipante a selezione automatica
(otto partecipanti disponibili su questo host). Range, chiavi puntuali
e top 16 hanno controlli automatici separati nella sintesi.
[Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/raw/warm-reads.jsonl) [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/summary.json)

## Otto UPDATE, riapertura e opzione paginata

Otto UPDATE modificano sette chiavi, inclusa una seconda scrittura
sulla stessa chiave. Dopo la chiusura, il carico su file riapre il
database nella cache del sistema e misura una prima ricerca per chiave.
L’oracolo verifica tutte le righe. Le celle indicano GlifiStore / riferimento.

| Righe | 8 UPDATE memoria, µs | 8 UPDATE file, ms | Riapertura e primo lookup, ms |
| ---: | ---: | ---: | ---: |
| 50.000 | 31,917 / 48,750 | 15,044 / 11,087 | 1,257 / 0,528 |
| 100.000 | 34,834 / 61,791 | 15,482 / 10,366 | 2,498 / 0,522 |

Il profilo sperimentale usa la persistenza BIGINT paginata verificata
su una tabella da 512 righe. È una popolazione separata.

| 512 righe su file | UPDATE e ritiro WAL, ms | File dopo la chiusura, KiB |
| --- | ---: | ---: |
| Ordinario | 15,965 / 10,973 | 48 / 16 |
| Opzione paginata | 16,687 / 12,284 | 80 / 16 |

[Dati e statistiche](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/extended/extended-summary.json) [Riproduzione](extended/extended-reproduction.txt)

## Picco RSS e ingombro

Nove coppie di processi isolati per scenario eseguono caricamento e
aggregazione. Il massimo RSS include avvio, dati dei parametri e
verifica, insieme alla riapertura per il percorso su file. Il file
principale è misurato dopo la chiusura. Le celle riportano MiB
GlifiStore / riferimento.

| Righe | Picco RSS memoria | Picco RSS file | File principale |
| ---: | ---: | ---: | ---: |
| 50.000 | 10,20 / 10,67 | 11,23 / 10,83 | 0,89 / 0,62 |
| 100.000 | 14,50 / 14,97 | 16,41 / 15,11 | 1,75 / 1,28 |

[Processi isolati](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/raw/isolated-rss.jsonl) [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/summary.json)

## Limiti effettivi

| Misura | GlifiStore | Riferimento |
| --- | ---: | ---: |
| Colonne per tabella nella configurazione misurata | 10.000 | 2.000 |
| Byte per istruzione SQL | 1.048.576 | 1.000.000.000 |
| Profondità espressioni | 128 | 1.000 |
| Righe per tabella | 100.000 | Limite determinato dal formato e dalle risorse |
| Catalogo corrente | 1.000.000 di celle, 64 MiB serializzati | Limite del file configurato in pagine |

Il limite configurato del riferimento è 4.294.967.294 pagine da 4.096
byte. Gli esperimenti si fermano alle cardinalità dichiarate sopra.
La larghezza di schema, il limite di istruzione e l'archiviazione dei
dati sono vincoli separati. [Limiti effettivi registrati](https://github.com/gipidevdor/GlifiStore/blob/8313d2e3eea3cd78dfa2559aefedeeca3f20eb91/engineering/evidence/native-reference-complete-local-2026-12-01/raw/paired/bulk-file-100000-1.jsonl)

## Correttezza e perimetro

Passati tutti i 72 test Release. Cinque fixture differenziali hanno
verificato 149 query e 88 statement su ciascun motore. I dati comprendono
432 campioni stock, 72 osservazioni RSS, 630 osservazioni di lettura,
108 campioni del confronto esteso e 72 transazioni nel controllo di riuso.
Ogni campione accettato è stato verificato. Per le letture ripetute ogni
campione contiene il tempo medio per query. Le tabelle riportano la
mediana fra campioni. Le esecuzioni sono seriali salvo il controllo
esplicito di partecipazione automatica.
La matrice di prestazione copre questo sottoinsieme SQL e la cache
calda dichiarata. Concorrenza fra processi, perdita di alimentazione,
cache fredda e carichi oltre RAM richiedono campagne proprie.
[Test Release](release-tests.log) [Modello](../../../docs/spec/models/reference-comparison.md)
