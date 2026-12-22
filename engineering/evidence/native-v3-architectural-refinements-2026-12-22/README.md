# Rafforzamento architetturale V3, mutazioni sparse e operatori tipizzati

Evidenza `GFS-EVID-NATIVE-V3-ARCHITECTURAL-REFINEMENTS-20261222`.
Campagna nativa Release del 22 dicembre 2026 su Apple M4 arm64, Mac16,3,
10 processori logici, 16 GiB RAM, macOS 27.3.1 (26C91), APFS e Apple Clang
21.0.0. Il precedente sorgente effettivamente misurato è stato ricostruito
applicando la patch della campagna compact-redo a `d973c77872e37b33c91cf4a1df7c26ce1989d955`.
Il controllo di ogni file del [manifesto precedente](prior-source-sha256.txt)
ha confermato `7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`.
Il commit di base locale `6067da5dc5d98fa567c17321aae67f415b98cbb9`, conservato dal ramo
`codex/benchmark-base-v3-compact-redo-reuse-20261222`, contiene lo stesso albero.
[metadati Git](prior-git-commit.txt) e [comandi](reproduction-commands.txt)
consentono la ricostruzione verificabile. Il [manifesto candidato](candidate-source-sha256.txt)
identifica `16a3ad757d4fa6e44a8495631c8d363f628a4f9fdf2c2cc4ef389b0fa3e1930c`.
Il manifesto corrisponde anche al sorgente corrente al termine della campagna.

## Archivio delle misure

La campagna storica è archiviata integralmente nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/README.md)
`b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`. I quattro file delle osservazioni finali e delle statistiche
sono recuperabili da quel commit. I sorgenti dei probe, i comandi, le impronte
originali, i rapporti e tutte le evidenze di correttezza rimangono in questo checkout.

## Rapporto e riproducibilità

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/results.md), [statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/paired-raw.jsonl.gz), [validatore](validator.log),
  [ambiente](environment.json), [comandi effettivi](commands.jsonl),
  [esito](outcome.json) e [monitor delle compilazioni concorrenti](contention-monitor.log).
- [Patch sorgente completa da d973c77](candidate-source.patch.gz),
  [compilazione precedente](prior-compile-commands.json.gz) e
  [compilazione candidata](candidate-compile-commands.json.gz).
- [Probe reclamation](reclamation_probe.cpp), [runner appaiato](reclamation_campaign.py),
  [risultati grezzi](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/reclamation-raw.jsonl), [statistiche](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-architectural-refinements-2026-12-22/reclamation-summary.csv),
  [comandi](reclamation-commands.jsonl) e [impronte](reclamation-probe-sha256.txt).

Tutte le 355 osservazioni indipendenti in 25 profili hanno superato gli
oracoli esatti. Il validatore offline ha ricalcolato 3.386 righe statistiche.
La campagna intermedia, anch'essa validata, aveva evidenziato la scansione
residua degli UPDATE con RowId discontinui. Le osservazioni finali includono
il percorso rank-independent e quello per intervalli brevi. I campioni
intermedi sono superati e sono stati rimossi. I confronti riportano mediane
separate dei bracci. Le statistiche appaiate e gli estremi sono conservati nel
CSV. Il gate prestazionale protetto rimane inconclusivo perché la build
macOS ammessa dal contratto è 26B131, mentre l'host corrente usa 26C91.

## Raffinamenti attivi

- Il [write set per chiave](../../../docs/spec/models/v3-sparse-transaction-write-set.md)
  conserva fino a 256 modifiche nette su chiave BIGINT unaria con al più 32
  colonne BIGINT non nullable, sotto lo snapshot e il descrittore verificato.
  Gli INSERT e DELETE puntuali evitano la ricostruzione integrale della
  tabella. Gli UPDATE puntuali su RowId discontinui ammettono una prova
  di costo completo delle espressioni fixed-width. Gli UPDATE su intervalli
  primari con al più 64 chiavi candidate eseguono probe qualificati e
  valutazione in ordine RowId. Per 1–64 sostituzioni con chiavi e identità
  invariate il writer copia l'unione dei percorsi della directory,
  riutilizzando l'indice, il segmento e i riferimenti immutati. I percorsi
  non ammessi mantengono lo staging paginato ordinario. La misura CRUD usa
  transazioni esplicite. L'UPDATE range autocommit continua attraverso il
  preparatore ordinario.
- Il [binding scalare privato](../../../docs/spec/models/borrowed-select-input.md#execution-private-bound-scalar-roots)
  legge direttamente gli ordinali tipizzati per le forme ammesse. Lo scan
  nativo può fondere filtro e proiezione BIGINT. Il matcher equi-JOIN residente
  usa una tabella di intervalli su span signed limitato, riutilizzando le
  prove di lavoro e mantenendo l'ordine degli ordinali. Le strategie
  generali e gli errori mantengono il loro contratto.
- La [preparazione privata concorrente](../../../docs/spec/models/v3-concurrent-private-preparation.md)
  ammette transazioni distinte sulle lane limitate, con checkpoint immutabile
  e mutex di ammissione dedicato. L'INSERT keyless autocommit può rilasciare
  il gate esclusivo durante la preparazione privata, mantenendo l'autorità
  writer. La pubblicazione, il controllo dei conflitti a granularità tabella
  e le sincronizzazioni durevoli restano serializzati.
- Il [descriptor TEXT contiguo](../../../docs/adr/0079-v3-contiguous-text-overflow.md)
  evita una pagina indice per ogni run qualificato. Tutti i chunk sono
  ancora verificati per owner, nascita, ordinale, estensione e checksum.
  Chiavi esterne e allocazioni frammentate usano il percorso indicizzato.
- Il [censimento reclamation](../../../docs/adr/0080-v3-reuse-live-reclamation-census.md)
  evita una seconda percorrenza del grafo nel solo commit live certificato,
  verificando owner, anchor, RootSet e sequenza delle coordinate. Il
  commit raw e il recovery mantengono la verifica indipendente.

## Mutazioni misurate a 100.000 righe

Le prime quattro righe isolano la preparazione SQL della transazione.
Le altre comprendono il commit durevole e il checkpoint del caso misurato.

| Operazione | Delta precedente → candidato | Consolidato precedente → candidato | Riferimento |
| --- | ---: | ---: | ---: |
| INSERT singolo, esecuzione | 32,714 ms → 47,375 µs | 32,907 ms → 40,875 µs | 6,083 µs |
| DELETE singolo, esecuzione | 43,798 ms → 27,541 µs | 44,019 ms → 27,916 µs | 5,542 µs |
| UPDATE singolo, esecuzione | 43,673 ms → 76,875 µs | 44,176 ms → 81,625 µs | 7,917 µs |
| UPDATE gruppo, esecuzione | 60,321 ms → 0,624 ms | 61,442 ms → 0,630 ms | 34,083 µs |
| UPDATE singolo, totale | 56,127 ms → 11,665 ms | 55,188 ms → 12,258 ms | 11,931 ms |
| UPDATE gruppo, totale | 108,772 ms → 14,127 ms | 109,882 ms → 13,357 ms | 11,953 ms |
| INSERT gruppo, totale | 82,9 ms → 101,1 ms | 83,0 ms → 100,0 ms | 11,9 ms |
| DELETE gruppo, esecuzione | 60,558 ms → 63,063 ms | 61,179 ms → 61,998 ms | 8,583 µs |

I guadagni della fase SQL derivano dall'eliminazione della scansione e
materializzazione della tabella, dalla verifica puntuale dell'indice e
dalla copia delle sole porzioni di directory interessate. Il debito logico
resta verificato. L'INSERT multiplo prepara rapidamente il write set ma
il commit può ricostruire ancora il sorgente e l'indice: il totale
peggiora in questo profilo. Il DELETE di intervallo usa la trasformazione
ordinaria. Un nuovo editor multi-punto di inserimenti ed erasure deve
copiare l'unione dei percorsi B+tree, governando split, fence, tombstone e
pagine ritirate in un unico piano privato.

## Recupero esplicito pagine

Cinque coppie a ogni scala, stessi file iniziali creati con il sorgente
precedente, 30 colonne BIGINT e 255 crediti recuperati. Il confine misurato
include il censimento, il commit e l'acknowledgement ed esclude il setup,
la copia iniziale, il reopen e l'oracolo di ogni cella. In ogni coppia
il file finale è identico byte per byte e il WAL è vuoto. La verifica
indipendente ha rilevato 20 osservazioni accettate e 10 coppie.

| Righe vive | Wall precedente → candidato | CPU precedente → candidato | RSS precedente → candidato | Rapporto mediano appaiato wall |
| ---: | ---: | ---: | ---: | ---: |
| 10.000 | 29,135 → 25,538 ms | 10,683 → 7,033 ms | 10,188 → 10,156 MiB | 0,858× [0,804, 0,882] |
| 100.000 | 96,331 → 58,937 ms | 76,985 → 40,726 ms | 10,172 → 10,156 MiB | 0,608× [0,586, 0,622] |

A 100.000 righe il rapporto CPU appaiato è 0,528×. Entrambi i bracci
attribuiscono 8.413.184 byte scritti al processo durante il confine e zero
byte di letture fisiche con i file di controllo in cache. Il costo in
letture logiche del grafo diminuisce, mentre le immagini e le richieste
full-sync sono identiche. Il file conserva l'estensione iniziale e la
reclamation rende disponibili i crediti per il riuso futuro.

## Scala, concorrenza e limiti residui

Il caricamento SQL di 1.000.000 righe × 30 colonne raggiunge 347.592 e
348.345 righe/s contro 312.870 del riferimento. Il commit e checkpoint circa
595 e 596 ms contro 113 ms. Il file principale resta 129,797 e 259,734
MiB contro 89,723 MiB. Nel profilo partizionato da 1 GiB, l'estensione
scende di 128 MiB a 1.159/1.160,5 MiB contro 1.028,25 MiB, con una sola
coppia per modalità. Il controllo a otto lettori conserva 447.699/360.503
operazioni/s contro 356.349. Il writer concorrente rimane inferiore. Il
raggruppamento JOIN a 100.000 righe è vicino al riferimento, mentre
le JOIN a tre relazioni e il picco RSS analitico conservano un divario.
L'occupazione di processo comprende setup, motore e oracoli, quindi non
isola la memoria privata di una singola operazione.

Restano aperti la pubblicazione batch degli INSERT/DELETE, il supporto
alle forme di DML non ammesse dalla prova fixed-width, la separazione
tra revisioni logiche e fisiche, OCC per riga e intervallo, allocatore
persistente con retirement incrementale, WAL multi-transazione con group
commit e checkpoint indipendente, IR relazionale completo, optimizer
cost-based, indici secondari e composti, segmenti colonnari multi-tipo e
consolidamento incrementale/adattivo. I modelli proposti per [redo
multigenerazione](../../../docs/spec/models/v3-multigeneration-redo.md),
[directory order-statistic](../../../docs/spec/models/v3-order-statistic-row-directory.md),
[debito logico](../../../docs/spec/models/relational-logical-work.md) e
[memoria degli operatori](../../../docs/spec/models/operator-memory-authority.md)
stabiliscono le dipendenze operative per le implementazioni successive.

## Verifica software e limiti dell'evidenza

La suite Release ha superato 115/115 test, compresi i nuovi controlli
metamorfici SQL (100 predicati/fasi, 515 interrogazioni), l'esplorazione
indipendente del modello finito (1.661 stati, 6.490 transizioni), gli
interleaving di staging privato, i witness di overflow contiguo, il
censimento live, gli UPDATE gapped/range, le prove di primo errore e
le regressioni per duplicati dopo consolidamento. La prova finita
riguarda una astrazione entro limiti dichiarati, separata dai test di
codec, fault e recovery reali. La prima integrazione ha corretto una
fixture di overlap autocommit che non superava la soglia resident del
buffer prima del checkpoint. La configurazione definitiva forza lo spill.
La qualificazione fisica della durabilità, la formalizzazione completa,
il DAL, la copertura strutturale e l'indipendenza di verifica rimangono aperti.

La suite ASan/UBSan ha superato 115/115 test e il consumer installato ha
superato il quickstart. Durante l'analisi statica il comparatore del test
metamorfico è stato rifinito per memorizzare l'identità separatamente dai
valori spostabili. Il manifesto produttivo e le osservazioni Release sono
rimasti identici. La patch sorgente conservata include la correzione del
test. Nel riprendere la build di analisi incrementale dopo la seconda
integrazione sono stati inoltre invalidati esplicitamente gli oggetti dei
quattro file produttivi modificati, perché le date del worktree copiato
precedevano alcune compilazioni intermedie. I log intermedi conservano
questi esiti per spiegare la verifica finale.

ThreadSanitizer ha superato i 35 test distinti del profilo concorrenza,
con 32 test nella selezione ordinaria e quattro nella selezione lunga
(il gate formato è comune alle due selezioni). La suite include
l'overlap deterministico delle preparazioni private, la pubblicazione e
il recovery, gli snapshot e le strategie di esecuzione dei dati paginati.

L'analisi statica finale ha completato la build di tutti i target nativi
abilitati. L'oracolo metamorfico corretto ha superato una seconda
esecuzione con ThreadSanitizer e nel profilo Debug con analisi statica,
entrambi con il gate di formattazione. I log finali sono
`analyze-build.log.gz`, `tsan-metamorphic-tests.log` e
`metamorphic-final-tests.log`.
