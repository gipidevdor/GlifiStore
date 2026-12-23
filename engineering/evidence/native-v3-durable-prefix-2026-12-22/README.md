# Evoluzione V3 della durabilità, concorrenza per riga ed esecuzione tipizzata

Evidenza `GFS-EVID-NATIVE-V3-DURABLE-PREFIX-20261222`.
La revisione precedente è il commit pubblico
`b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`. Il confronto usa
worktree e librerie native Release indipendenti, lo stesso host Apple
M4 arm64, macOS 27.3.1 (26C91), APFS e le impostazioni del motore
SQL di riferimento fissate dai probe. Il confronto di sistema conserva
i suoi confini ordinari; i profili di durabilità opzionali hanno
misure e oracoli specifici.

## Refinement e autorità

- [Redo installato trattenuto](../../../docs/spec/models/v3-retained-redo-prefix.md)
  ([ADR 0081](../../../docs/adr/0081-v3-retained-redo-prefix.md)).
  Le piccole transazioni ammesse sincronizzano WAL e home prima della
  conferma. Il ritiro del log si ammortizza su un prefisso di
  massimo otto record e 1 MiB fisico e logico. Il checkpoint esplicito,
  i limiti e il recovery mantengono l'autorità originale.
- [Intento sigillato di coda](../../../docs/spec/models/v3-tail-intent.md)
  ([ADR 0084](../../../docs/adr/0084-v3-tail-intent.md)).
  Una grande estensione strettamente fresca può evitare la scrittura
  duplicata delle immagini complete nel WAL. Le cinque sincronizzazioni
  ordinano intento, dati completi, sigillo, anchor e ritiro.
  Un sigillo completo autorizza il recovery del target; un intento
  non sigillato consente solo il rollback della coda dopo la verifica
  della base esatta. La modalità è opzionale.
- [Set di mutazioni sparse](../../../docs/spec/models/v3-sparse-transaction-write-set.md)
  ([ADR 0082](../../../docs/adr/0082-v3-bounded-sparse-net-publication.md)):
  fino a 64 chiavi ammesse, compresi inserimenti, eliminazioni,
  sostituzioni e reinserimenti, mantengono gli owner non modificati
  mediante l'unione dei cammini di directory e indice.
- [Validazione per versione della riga](../../../docs/spec/models/v3-row-version-validation.md)
  ([ADR 0083](../../../docs/adr/0083-v3-exact-hit-row-validation.md)) e
  [revisioni logiche e fisiche](../../../docs/spec/models/v3-logical-table-revisions.md)
  ([ADR 0086](../../../docs/adr/0086-v3-logical-table-revisions.md)).
  Le operazioni esatte ammesse confrontano appartenenza, RowId, versioni
  e valori sotto gli owner effettivi. Il puro consolidamento non
  invalida una dipendenza logica di sola osservazione. L'owner privato
  può riadattare le sostituzioni puntuali attraverso il solo cambio di
  collocazione. Le altre dipendenze conservano la validazione di tabella.
- [Segmenti di coordinate esatte](../../../docs/spec/models/v3-typed-coordinate-segments.md)
  ([ADR 0085](../../../docs/adr/0085-v3-typed-coordinate-column-segments.md)).
  Il modo tipizzato lega ciascun gruppo al tipo SQL, alle dichiarazioni
  e alla validità. BIGINT, BOOLEAN, DATE, DECIMAL, TIMESTAMP, TIME,
  varianti con fuso orario e le due famiglie di intervalli partecipano
  al profilo misto ammesso. TEXT e REAL conservano i percorsi a righe.
  Il nuovo decoder verifica le coordinate effettive e riusa i valori
  già controllati nelle scansioni.
- [JOIN paginati](../../../docs/spec/models/v3-paged-joins.md) e
  [autorità della memoria](../../../docs/spec/models/operator-memory-authority.md).
  Le sorgenti esatte hanno rappresentazioni intermedie a celle native
  paginabili, le chiavi composte confrontano tuple tipizzate e la
  congiunzione di uguaglianze ammissibile contempla il costo esatto del
  percorso ordinario prima dell'emissione. Gli owner di righe residenti
  delle query relazionali competono per 4 MiB per database e un massimo
  di 1 MiB per statement; l'ammissione può delegare allo spill paginato.

L'implementazione mantiene un catalogo, un'autorità transazionale e il
formato V3 con discriminator canonici. La validazione generale per
intervalli e phantom, il group commit, la conferma da WAL prima
dell'installazione home, il registro incrementale delle pagine ritirate,
gli indici secondari e composti persistenti, le statistiche per segmento,
l'optimizer relazionale generale e il consolidamento adattivo in
background rimangono aperture. Le misure separate delle modalità
opzionali non vengono attribuite al default.

## Archivio delle misure

La campagna storica è archiviata integralmente nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md)
`09592a75dd59c50775326f46dcb464c738d22ab7`. I dodici file delle osservazioni finali e delle statistiche
sono recuperabili da quel commit. I sorgenti dei probe, i comandi, le impronte
originali, i rapporti e tutte le evidenze di correttezza rimangono in questo checkout.

## Risultati accettati

Il [rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/results.md) documenta ciascuna mediana, la dispersione
appaiata per il sistema, i profili specifici e gli indicatori di memoria,
I/O, throughput e latenza. Il manifesto sorgente candidato è
`cad0479de3be8c8f68fb798027a8ddf314024215370670ebfb8c35d2357d5cec`.
La patch esatta rispetto al commit precedente è in
[`candidate-source.patch.gz`](candidate-source.patch.gz), con i manifesti
SHA-256 per le due revisioni e i comandi di compilazione Release.

Il sistema ordinario accetta 355 osservazioni in 25 profili. Il validatore
indipendente ricalcola 3.386 righe statistiche. Le misure dedicate di
piccoli commit, preparazioni sullo stesso snapshot e caricamenti durevoli
accettano rispettivamente 60, 20 e 60 osservazioni. I dieci tipi esatti
misti hanno 60 osservazioni indipendenti. Il primo tentativo del runner
commit era stato respinto per una durata nulla del checkpoint senza WAL
della revisione precedente. La nuova verifica ammette lo zero soltanto
quando il WAL prima del checkpoint è vuoto. Le 27 osservazioni parziali
sono state scartate. Il nuovo giro completo conserva le durate nulle reali
(2 nel piccolo profilo e 6 nei profili bulk). I controlli finali ricalcolano
tutte le statistiche senza modificare le misure.

| Carico | V3 precedente | V3 candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 100k, conferma puntuale P50 con prefisso (ms) | 11,800 | 7,693 | 3,946 |
| 100k, operazioni/s incluso checkpoint con prefisso | 84,67 | 124,01 | 254,48 |
| 100k, conflitti tra writer disgiunti da stessa radice | 48 | 0 | — |
| 100k, INSERT di 32 righe consolidato (ms) | 102,634 | 11,966 | 11,960 |
| 100k, DELETE di 32 righe delta (ms) | 112,489 | 13,619 | 11,970 |
| 100k, JOIN + aggregazione delta (ms) | 24,356 | 20,223 | 23,493 |
| 1M × 30, commit e checkpoint bulk con intento (ms) | 656,001 | 573,361 | 152,791 |
| 1M × 30, caricamento bulk totale con intento (s) | 3,510 | 3,374 | 3,422 |

Il candidato ordinario raggiunge 85,46 op/s nel controllo puntuale da
100k righe, con P50 di 11,752 ms. Il prefisso opzionale aumenta le scritture
attribuite del 5,26%. L'intento riduce i byte attribuiti durante commit da
573.739.008 a 386.523.136, conservando identica estensione principale.
L'indipendente [testimone I/O](durable-protocol-witness.json) rileva
187.231.848 byte richiesti al WAL nel percorso ordinario e 208 nell'intento,
con sequenze WMW e WMWMW e le stesse scritture richieste a main e staging.
Le due scale inferiori confermano il fallback. Tutte le celle sono
verificate anche dopo riapertura. Il carico bulk ha dati, geometria e
confini distinti dal profilo standard di un milione di righe.

I quattro writer sullo stesso snapshot pubblicano 64 effetti identici, con
48 conflitti nel precedente e zero nel candidato, a entrambe le scale.
La durata totale a 100k è 1,573→1,569 s. La serializzazione del commit
continua a dominare il tempo totale. I lettori concorrenti con otto client
raggiungono 462.050 e 371.230 op/s in delta e consolidato, a fronte di
351.281 del riferimento. Le scritture nel carico misto ordinario rimangono
88,26 e 85,05 op/s contro 246,10. Per il JOIN con aggregazione il candidato
ottiene 20,22 e 22,44 ms contro 23,49 ms del riferimento.

Il costo di costruzione di un segmento misto effettivo è maggiore del
precedente cambio di soli metadati. A 100k × 10, COUNT caldo passa da
47,944 a 44,386 ms nel braccio consolidato, l'intervallo da 34,506 a
33,595 ms e il lookup caldo da 35,251 a 95,438 µs. L'estensione aumenta da
13,531 a 21,984 MiB. Il consolidamento fisico costa 178,375 ms dopo
12,145 ms del percorso precedente. Queste differenze richiedono ancora
lavoro su statistiche, compressione e accesso casuale.

La riapertura e il lookup BIGINT ripetuto a un milione di righe restano
più rapidi del riferimento, anche con l'aumento della latenza del lookup
delta da 2,209 a 2,792 µs. L'RSS mediano consolidato del profilo analitico
100k aumenta da 28,875 a 37,422 MiB. Le misure del sistema non isolano la
causa di questo aumento. La qualifica del gate prestazionale protetto
rimane inconclusiva per build macOS 26C91 anziché 26B131.

### JOIN composte e pressione di memoria

Le 200 osservazioni dei JOIN composti coprono otto profili e completano
un totale di 755 osservazioni accettate. Le coppie risultanti, le sei celle
per coppia, la rappresentazione fisica e gli esiti di lavoro/fallimento
sono verificati. Il profilo ON selettivo su 1.024 × 1.024 passa da 316,732
ms a 628,58 µs in delta e da 315,106 ms a 708,58 µs consolidato, contro
960,08 µs di riferimento. I rapporti appaiati corrispondono a speedup di
505,429× e 444,705×. Il profilo ON skew passa da 35,167 a 3,227 ms e da
35,364 a 3,234 ms, contro 5,238 ms. Il profilo ON piccolo resta sul percorso
ordinario con lievi regressioni appaiate. I JOIN USING su 20k × 20k
passano da 1.622,970 a 334,508 ms e da 1.627,863 a 336,228 ms, ancora sopra
28,610 ms del riferimento. Il picco RSS scende da 26,828 a 24,406 MiB e da
30,922 a 28,453 MiB contro 21,156 MiB. Il report specifico è disponibile
in [compound-results.md](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/compound-results.md).

Il monitor delle campagne registra la normale attività del sistema e
un breve picco di ScreenTimeAgent/contactsd durante i controlli dedicati.
Non sono state eseguite compilazioni o campagne GlifiStore concorrenti.
I [log di monitoraggio](dedicated-contention-monitor.log) documentano
l'interferenza osservata e le singole misure restano appaiate e ripetute.

## Verifica nativa e identità del sorgente

La prima integrazione Release supera 115/115 test dopo la correzione di due
fixture e del trattamento transazionale dei miss, con i log di integrazione
conservati. L'analisi statica di tutti i target nativi abilitati supera il
profilo `analyze`, incluso il ricontrollo finale delle modifiche ai test.
I controlli finiti esplorano 1.661 stati e 6.490 transizioni nel modello
originario, 167 e 348 nel prefisso trattenuto, 201 e 420 nell'intento
sigillato. Sono esplorazioni finite, con obblighi di refinement e di
qualificazione fisica aperti.

La prima suite ASan/UBSan supera 115/115. Il primo giro ThreadSanitizer
termina 33/35 casi entro i limiti, con timeout a 60 s nei due casi combinati
`paged_execution` e `paged_join_coordinates`. Nessun errore di race è
segnalato. La [patch di separazione dei test](paged-engine-test-split.patch)
sposta le invocazioni di quattro fixture esistenti in tre nuovi casi,
conservando le asserzioni, i limiti di 60 s, le etichette e l'assegnazione
alla copertura. La suite pubblica V3 supera TSan in 38,41 s. I cinque casi
relazionali ripartiti superano la verifica in 32,95, 38,88, 28,51, 4,50 e
44,23 s. Con la fixture di formato ripetuta, le due selezioni coprono tutti
i 38 casi distinti dell'inventario finale ThreadSanitizer.

Dopo la separazione, Release e ASan/UBSan superano entrambi 118/118. I 203 file sorgente e benchmark
misurati sono invariati a livello di byte. Le due differenze del manifesto
misurato si limitano alla registrazione CTest e al routing della copertura
in `CMakeLists.txt` e `cmake/QualityChecks.cmake`. Il solo ulteriore file
modificato è `tests/engine_tests.cpp`, con la separazione delle invocazioni.
I 159 comandi di compilazione Release sono identici normalizzando il percorso
di build privato. Il manifesto finale di verifica ha impronta SHA-256
`f22c33c5e41e0d492b7ba70f09413bb3c7765963f9690669bc8b27f72238a071`.
La [patch misurata](candidate-source.patch.gz) ricostruisce il precedente
manifesto esatto, e la patch di separazione riproduce il set finale.
Il [log di integrità](verification-source-diff.log) e il
[confronto dei comandi](release-compile-equivalence.log) documentano
esplicitamente questa distinzione. Restano aperti la qualifica protetta
dell'host e la qualifica fisica della durabilità.
