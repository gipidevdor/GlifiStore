# Confronto nativo storico

Sessione del 30 novembre 2026 su Apple M4 arm64, macOS 27.2.1 (26B131),
APFS su SSD interno e Apple Clang 21.0.0 con SDK 27.2. Entrambi i motori
sono stati eseguiti in serie. La build GlifiStore è Release con
`-O3 -DNDEBUG` e un worker. La libreria di riferimento 3.54.1 proviene da
Homebrew. I record mostrano versione, opzioni effettive e impostazioni.

Le sorgenti misurate corrispondono al commit `019956947b262f27be0acfbf04b83e2da58e9a47`.
I digest e il database di compilazione identificano i file della prova.
Il risultato è un'osservazione locale.

Ogni cella contiene le mediane GlifiStore / riferimento. Le mediane dei
totali si calcolano sui totali dei singoli campioni. Per lo stock ci sono
nove coppie per scenario, con tre serie da nove per l'UPDATE in memoria.
L'ordine dei motori è alternato. Ogni campione verifica risultati esatti.

## Inserimento e aggregazioni

Tabelle fresche, senza indice, con due colonne BIGINT non nulle. I batch
di INSERT hanno al massimo 128 righe e ogni chiamata prepara la propria
istruzione SQL. La query verifica COUNT e due SUM sul database già aperto.
I tempi sono in millisecondi.

| Righe | INSERT memoria | INSERT file | Aggregazione memoria | Aggregazione file |
| ---: | ---: | ---: | ---: | ---: |
| 1.000 | 0,493 / 0,266 | 14,944 / 12,941 | 0,005 / 0,050 | 0,019 / 0,161 |
| 10.000 | 5,156 / 2,636 | 20,924 / 14,164 | 0,013 / 0,475 | 0,026 / 0,630 |
| 50.000 | 24,319 / 13,473 | 40,914 / 28,935 | 0,057 / 2,310 | 0,053 / 2,314 |
| 100.000 | 50,634 / 26,946 | 67,925 / 46,068 | 0,089 / 4,560 | 0,095 / 4,610 |

GlifiStore usa celle intere native e riduce somme per blocchi in questo
schema. Il percorso ammette somme a uno o due campi senza base colonnare
e usa controlli sui prefissi per mantenere il comportamento in overflow.

## Aggiornamento puntuale

Due colonne intere con chiave primaria. Il comparatore aggiorna la prima
chiave dopo il popolamento. Il totale include BEGIN, UPDATE e commit.
Su file include anche il ritiro del WAL.

| Righe | Memoria, µs | File, ms |
| ---: | ---: | ---: |
| 1.000 | 3,833 / 3,625 | 14,975 / 11,023 |
| 10.000 | 4,208 / 3,834 | 15,003 / 11,052 |
| 50.000 | 6,125 / 5,334 | 14,990 / 11,044 |
| 100.000 | 8,167 / 6,583 | 15,005 / 10,993 |

La preparazione a 50.000 righe su file impiega 9,417 / 11,334 µs. I commit
nativi richiedono 14,981 / 7,920 ms. Il commit fino al ritiro dei due WAL richiede
14,981 / 11,035 ms. Il file di riferimento manteneva 4.152 byte di WAL
dopo il solo commit. Entrambi i WAL risultavano vuoti dopo il ritiro.

Il riferimento su file usa WAL, synchronous FULL, fullfsync e
checkpoint_fullfsync attivi e autocheckpoint disabilitato. Il driver
attende TRUNCATE dopo il commit. GlifiStore ritira il WAL durante il commit
e richiede F_FULLFSYNC su Darwin. I tempi riguardano il percorso osservato
con queste impostazioni. La qualifica fisica a perdita di alimentazione
richiede una prova separata.

L'adattatore paginato sperimentale verifica il formato effettivo dopo
il popolamento e la riapertura. A 512 righe il totale su file è 15,028 / 10,955 ms
per il confronto ordinario e 15,818 / 11,888 ms per il confronto con l'opzione
paginata. La seconda misura richiede l’opzione e uno schema paginato ammesso.

## Otto UPDATE e riapertura

Ogni transazione aggiorna sette chiavi distribuite e sovrascrive una
di queste chiavi con il suo ottavo UPDATE. I due motori verificano tutte
le righe dopo il commit e anche dopo la riapertura su file. Le nove coppie
per scenario alternano processi dei due motori. La riapertura segue subito
la chiusura del file verificato e beneficia della cache del sistema.
Il primo SELECT cerca una chiave primaria esistente e verifica il valore.

| Righe | 8 UPDATE memoria, µs | 8 UPDATE file, ms | Apertura e primo lookup, ms |
| ---: | ---: | ---: | ---: |
| 50.000 | 34,708 / 48,833 | 15,001 / 11,875 | 2,824 / 0,471 |
| 100.000 | 35,793 / 63,499 | 15,010 / 11,013 | 5,831 / 0,440 |

| Righe | Solo apertura, ms | Solo primo lookup, ms |
| ---: | ---: | ---: |
| 50.000 | 2,564 / 0,083 | 0,265 / 0,378 |
| 100.000 | 5,296 / 0,085 | 0,558 / 0,360 |

L'apertura ordinaria di GlifiStore decodifica il catalogo. Il riferimento
usa il percorso integer primary key nel piano osservato. Il primo lookup
dopo l'apertura comprende il lavoro rimandato al momento della lettura.

## RSS e dimensioni

Nove processi separati per motore e scenario eseguono il carico di
inserimento più aggregazione. Il massimo RSS rilevato da time su macOS
comprende avvio, dataset, parametri e verifica, inclusa la riapertura per
il file. Le dimensioni principali si riferiscono al file dopo la chiusura
su questo stesso carico. I valori sono in MiB.

| Righe | RSS memoria | RSS file | File principale |
| ---: | ---: | ---: | ---: |
| 50.000 | 6,80 / 7,27 | 7,86 / 7,41 | 0,89 / 0,62 |
| 100.000 | 11,11 / 11,58 | 13,03 / 11,73 | 1,75 / 1,28 |

## Evidenza e riproduzione

Verificati 468 campioni del comparatore, 72 osservazioni RSS e 72
campioni supplementari. Passati 75 test Release, comprese cinque fixture
differenziali e tre smoke test del comparatore. Risultati circoscritti
a questi dati e a questo host.

- [Dati grezzi](https://github.com/gipidevdor/GlifiStore/tree/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/raw) e [sintesi ricalcolata](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/summary.json)
- [Test Release](release-tests.log) e [piano di ricerca](reference-query-plan.log)
- [Identità sorgente](SOURCE_SHA256SUMS), [revisione immutabile](https://github.com/gipidevdor/GlifiStore/blob/019956947b262f27be0acfbf04b83e2da58e9a47/CMakeLists.txt) e [compilazione](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/compile-commands.json)
- [Identità del sistema](environment-before.log) e [link della libreria](linkage.log)
- [Riproduzione](reproduction.txt)

## Controllo nativo della riduzione per blocchi

Lo stesso driver misura GlifiStore prima e dopo la riduzione per blocchi.
Entrambe le build usano il layout BIGINT nativo. A 100.000 righe, su nove
coppie per modalità, la query con conteggio e due somme passa da 0,478 a
0,093 ms in memoria e da 0,479 a 0,114 ms su file. Il picco RSS del processo
passa da 11.583.488 a 11.681.792 byte in memoria e da 13.615.104 a
13.697.024 byte su file. I 36 campioni verificano i valori esatti. Le prove
su file verificano anche la riapertura, le dimensioni e il WAL ritirato.

- [Osservazioni del controllo](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/raw/vector-control-paired-rss.jsonl) e [riepilogo](https://github.com/gipidevdor/GlifiStore/blob/0d528b2d885925858100ade993da0862a59ebf59/engineering/evidence/native-reference-current-local-2026-11-30/vector-control-summary.json)
- [Sorgenti e test nativi](../native-bigint-delta-local-2026-11-30/README.md)
