# Letture SQL V3 dalle pagine

Dopo la riapertura di un file V3, GlifiStore carica i metadati del catalogo
e legge le pagine necessarie alle `SELECT` ammesse. A un milione di righe
per 30 colonne, aprire il file e leggere le prime otto righe richiede
da 4,46 a 5,00 ms e raggiunge un picco RSS di circa 5,92 MiB in entrambi i
layout.
[Decisione ADR 0052](../../../docs/adr/0052-v3-paged-sql-read.md)

## Un milione di righe, 30 colonne

Mediane di tre coppie. Il tempo include apertura e prima operazione SQL.
Il picco RSS riguarda l'intero processo misurato.

| Layout | Operazione | Prima (ms) | Paginato (ms) | RSS prima (MiB) | RSS paginato (MiB) |
| --- | --- | ---: | ---: | ---: | ---: |
| Delta | Prime 8 righe | 384,63 | 5,00 | 255,44 | 5,92 |
| Delta | Ricerca per chiave primaria | 378,60 | 4,71 | 255,48 | 5,81 |
| Delta | Chiave primaria assente | 358,41 | 300,32 | 255,39 | 5,78 |
| Delta | `COUNT(*)` | 452,17 | 99,85 | 255,42 | 5,88 |
| Delta | Ricerca in transazione esplicita | 350,82 | 4,23 | 255,50 | 5,81 |
| Delta | Query con `ORDER BY` | 405,35 | 393,35 | 255,45 | 255,42 |
| Consolidato | Prime 8 righe | 262,80 | 4,46 | 235,12 | 5,91 |
| Consolidato | Ricerca per chiave primaria | 259,48 | 4,64 | 235,16 | 5,81 |
| Consolidato | Chiave primaria assente | 263,09 | 216,07 | 235,08 | 5,81 |
| Consolidato | `COUNT(*)` | 263,25 | 72,50 | 235,14 | 5,89 |
| Consolidato | Ricerca in transazione esplicita | 268,95 | 3,97 | 235,17 | 5,84 |
| Consolidato | Query con `ORDER BY` | 259,48 | 263,22 | 235,17 | 235,14 |

La sola apertura nel caso delta delle prime otto righe passa da 384,52 a
4,78 ms. Il percorso a richiesta sposta le letture dalla riapertura alla
prima query. Sul delta, la sola ricerca di una chiave presente richiede circa
0,29 ms e il solo `COUNT(*)` circa 95,39 ms. Il conteggio percorre le
directory senza aprire le pagine dati. La conferma di una chiave assente
percorre la directory e controlla i record sotto lo stesso limite di lettura.
Le righe `BIGINT NOT NULL` del carico usano un buffer riutilizzabile per
la decodifica. Sul delta la sola query richiede circa 294,98 ms, con
un picco RSS di 5,78 MiB. La query con `ORDER BY` ricostruisce ancora il
catalogo residente e conserva un picco RSS comparabile. Sul delta, i tempi
osservati per apertura e ordinamento vanno da 314 a 436 ms prima della
modifica e da 334 a 402 ms con la modifica.

## Copertura

La prova usa 10.000, 100.000 e 1.000.000 di righe, 30 colonne, layout delta
e consolidato, su macOS arm64 con Apple M4 e APFS. Ogni coppia usa lo stesso
file. I 216 processi alternano l'ordine dei due eseguibili. Ogni singola
esecuzione verifica i risultati esatti. Il digest del file e il WAL vuoto
vengono verificati prima e dopo ciascuna serie sullo stesso file. L'apertura
è fredda rispetto al processo, con cache del filesystem gestita da macOS.

Il percorso copre letture da una tabella con proiezione scalare, filtro e
`OFFSET/FETCH`, conteggio senza filtro e ricerca ammessa su chiave primaria
singola `BIGINT`. Una transazione esplicita aperta a freddo può conservare
lo snapshot paginato durante il commit di un altro scrittore. La suite
verifica l'ordine degli errori, il rifiuto di pagine corrotte al primo
accesso e l'assenza di risultati parziali.

`JOIN`, `ORDER BY`, `GROUP BY` e funzioni finestra usano il percorso
residente. Anche le scritture generali e il consolidamento richiedono
strutture residenti. Il layout consolidato continua a persistere record
su pagine riga. I segmenti colonnari durevoli, il recupero dello spazio
delle pagine e la paginazione dell'intera esecuzione restano aperti.

## Dati e riproduzione

- [Mediane e intervalli archiviati per tutti i carichi](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-paged-reads-local-2026-12-12/summary.csv)
- [216 osservazioni grezze archiviate](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-paged-reads-local-2026-12-12/raw.jsonl.gz)
- [Ambiente, toolchain e digest degli eseguibili](environment.json)
- [Sorgenti misurati](SOURCE_SHA256SUMS) · [Sorgenti di partenza](PRIOR_SOURCE_SHA256SUMS)
- [Comandi di riproduzione](commands.txt)

La qualificazione storica si ferma prima dei test per l'impronta
incompatibile del benchmark RSS. I risultati si applicano ai carichi,
alle impostazioni e all'host misurati.
[Log della qualificazione](protected-profile.log)

## Verifica nativa

- 84 test Release, con confronto di riferimento e recupero dopo errori I/O. [Log](release-tests.log)
- 81 test ASan/UBSan e prova del pacchetto installato. [Log dei test](verify-tests.log) · [Log del pacchetto](verify-consumer.log)
- 19 test ThreadSanitizer, compreso lo snapshot mantenuto durante un altro commit. [Log](races-tests.log)
- Analisi statica di tutti i target nativi abilitati, inclusi benchmark, adattatori Metal e harness fuzz. [Log](analyze-build.log) · [Versione](analyze-tool-version.log)
- Formattazione nativa e generazione Doxygen. [Formattazione](format-check.log) · [Doxygen](doxygen.log)

[Impronte del report e dei dati conservati](SHA256SUMS)
