# V3 censimento del catalogo, rank, esecuzione tipizzata e reclamation incrementale

Evidenza `GFS-EVID-NATIVE-V3-CHECKED-RANK-REACHABILITY-20261223`.
La revisione precedente è il checkpoint locale completo e verificato
`4cf2405963b5f9bee1638f368d498d20704279dd`. Il worktree separato è pulito;
i 267 percorsi del manifesto finale di verifica del precedente risultato
sono stati ricontrollati. Il controllo dei 168 file di evidenza precedente
include il mantenimento dei tre CSV di copertura con terminatori originali.
Il candidato misurato è ricostruibile dalla patch congelata e dal manifesto
di verifica da 267 percorsi `3b220cfd83799095ba39fba92013f4fcb003b7e17dd9047adbbc4537ea59ef6a`.
Il manifesto finale dopo la correzione di estrazione del writer è
`c6b2f1bf81cd2cb6dde5ae3abea4db45fa15e5b5f9efeb9e9c00c9f62ee98e63`.
I due sorgenti della sola unità modificata generano lo stesso oggetto
Mach-O Release, SHA-256 `045c8751c2d77187bc63f35cfbb65be9b83662090629892dc65e59aa660ab588`.
La [prova di equivalenza](rank-lvalue-note.md) conserva i comandi e il confronto
byte per byte; la [ricostruzione finale](final-source-reconstruction.log)
applica entrambe le patch e verifica entrambi i manifesti.
Il manifesto del sorgente misurato contiene 206 percorsi, con SHA-256
`e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`;
il precedente ha SHA-256
`03cb8455b8835d6cda4e4092e36f6869c8f3e2c5dac52957dcbc3e8f6bf76d0a`.

## Raffinamenti implementati

- [ADR 0090](../../../docs/adr/0090-v3-checked-catalog-census.md) e
  [modello del censimento](../../../docs/spec/models/v3-catalog-census-reuse.md).
  Il primo checkpoint privato riusa le pagine controllate del cammino
  dell'indice BIGINT e dimostra la chiusura esatta mediante visite
  consecutive di tutti gli slot. Continua a verificare le righe e i
  riferimenti raggiunti e ad addebitare il lavoro di riferimento. Una
  geometria o una sequenza non ammessa conserva il percorso ordinario.
  Il [testimone I/O nativo](cold-census-read-witness.log) verifica 2.048
  chiavi ordinate: 4.100 richieste di lettura dell'indice nel percorso
  ordinario, quattro nel censimento ammesso e sei fino alla preparazione
  SQL. Con le chiavi incontrate in ordine inverso il censimento richiede
  otto letture e mantiene la passeggiata finale ordinaria.
- [ADR 0091](../../../docs/adr/0091-v3-counted-row-directory.md) e
  [modello del rank](../../../docs/spec/models/v3-order-statistic-row-directory.md).
  I nuovi branch mode 2 conservano i conteggi cumulativi delle righe vive.
  La prova completa sullo stesso owner abilita il rank esatto di RowId
  frammentati, incluso il lavoro logico di UPDATE puntuali e intervalli
  limitati. Append, cancellazione e sostituzione conservano i conteggi
  nel path-copy. File mode 0 restano leggibili; una costruzione completa
  fornisce il nuovo formato. Le prove verificano anche cicatrici delle
  cancellazioni e conteggi di fratelli alterati con somma totale invariata.
- [Autorità della memoria](../../../docs/spec/models/operator-memory-authority.md)
  e [JOIN](../../../docs/spec/models/relational-joins.md). I carrier di
  righe relazionali BIGINT nonnull ammessi mantengono le coordinate native
  compatte, i crediti residenti e il fallback paginato. La proiezione
  diretta derivata conserva i fatti tipizzati verificati; NULL extension,
  conversioni e altre geometrie utilizzano la rappresentazione ordinaria.
- [ADR 0092](../../../docs/adr/0092-v3-incremental-reachability.md) e
  [modello di raggiungibilità](../../../docs/spec/models/v3-incremental-reachability.md).
  Il proprietario esclusivo può conservare quattro prove di sottografi di
  tabelle immutate, con tetto di 32.768 letture per prova. Ogni
  pubblicazione invalida le prove che intersecano indirizzi sovrascritti.
  Raw commit, recovery e nuovi owner verificano il grafo indipendentemente.
  Il [testimone I/O](reclamation-read-witness.log) confronta file identici
  e registra 64→16 richieste di lettura dopo una modifica disgiunta. Una
  modifica alla tabella principale richiede nuovamente 70 letture.

Il sistema mantiene una sola autorità transazionale e un'unica famiglia
V3 di formati qualificati. Restano aperti la chiusura di catalogo
persistente incrementale, la validazione generale di predicati e assenze,
il group commit per storie SQL arbitrarie, indici secondari e compositi,
generalizzazione dell'optimizer, segmenti incrementali misti e background,
ledger di retirement persistente e qualificazione fisica.

## Verifica integrata

Il primo candidato ha superato 126/126 test Release. Durante la revisione
è emersa una condizione limite dell'output rank riutilizzato su radice
vuota o argomento non ammesso. La campagna provvisoria è stata interrotta
prima dell'accettazione. La correzione azzera il precedente rank prima di
qualsiasi ritorno e il nuovo controllo riutilizza la struttura dopo una
ricerca riuscita. Il candidato definitivo passa ancora 126/126 test
Release e il manifesto di ricostruzione finale verifica tutti i 267
percorsi. Le osservazioni provvisorie sono eliminate. Tutti i probe
sono ricollegati alle librerie definitive.

## Archivio delle misure

La campagna storica completa è conservata nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md) `e4eaa61778a197b414dfc7f7d25bacf2b0c3286d`. I dieci file di osservazioni e statistiche sono recuperabili da quel commit. I rapporti, i sorgenti dei probe, i comandi e le evidenze di correttezza rimangono in questo checkout.

## Campagne accettate

Il [rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/results.md) conserva 355 osservazioni di sistema
su 25 profili e 3.386 statistiche ricalcolate. Il [confronto delle
preparazioni a freddo](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-results.md) aggiunge 100 campioni, il
[reclamation](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-results.md) 40, le [JOIN tipizzate](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-results.md)
175 e il [rank](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/rank-results.md) 45, per un totale di 715 osservazioni
accettate, con i relativi ambienti, comandi e oracoli. I due testimoni
I/O restano controlli non temporali. Le misure sono eseguite in sequenza
con le compilazioni ferme. Il confronto generale usa il default;
le opzioni group commit e metadata COW sono misurate separatamente.

| Carico dedicato | V3 precedente | V3 candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 100k × 3, 8 writer, prima preparazione group+COW (ms) | 818,365 | 20,378 | 29,729 |
| 100k × 3, 8 writer, throughput group+COW (op/s) | 69,91 | 544,31 | 249,77 |
| 10k × 3, 8 writer, throughput group+COW (op/s) | 336,04 | 559,92 | 235,40 |
| 1M × 3, UPDATE puntuale su RowId gappati, preparazione mediana (ms) | 460,006 | 0,101 | 0,013 |
| 1M × 3, quattro UPDATE intervallo con commit/checkpoint (ms) | 3.986,541 | 45,922 | 48,013 |
| 999.999 × 30, secondo censimento dopo modifica disgiunta (ms) | 392,098 | 13,655 | — |
| 100k, JOIN tripla ripetuta, finestra stretta delta (µs) | 22,71 | 15,62 | 17,62 |
| 10k, JOIN tripla larga, 4.096 risultati delta (ms) | 7,496 | 4,509 | 0,726 |

Il group+COW a 100k registra ancora otto generazioni per 64 scritture e
1.998.848 B di scritture attribuite in entrambi i bracci. Il rapporto
appaiato di throughput è 7,813× sul predecessore e 2,136× sul riferimento;
RSS 14,688→14,781 MiB. Il caso con un writer continua a essere inferiore
al riferimento nel throughput completo; preparazione calda group+COW
100k P50 108,250→178,750 µs.

Con rank, il profilo 1M con cinque tombstone e tre colonne nonnull
riduce la crescita del file nel caso range da 318.701.568 a 458.752 B,
e le scritture attribuite da 1.172.996.096 a 737.280 B (riferimento
114.688 B). Il picco RSS resta 14,438 MiB contro 9,359. I quattro UPDATE
puntuali con checkpoint scendono da 1.947,637 a 44,995 ms contro 46,790.
La verifica delle celle riaperte a 1M usa finestre con al massimo
100.000 righe al di fuori della regione temporizzata, preservando tutti
gli input del workload. Il tentativo iniziale con l'oracolo owning
senza finestre eccedeva il limite di output e le osservazioni incomplete
sono state scartate.

Il secondo censimento incrementale del caso 999.999 × 30 recupera 73
pagine in entrambi i bracci, con file e WAL identici. La prima scansione
100k passa da 56,354 a 59,512 ms; il controllo 128 righe nel secondo
censimento mostra 12,735→13,537 ms. Il profilo quasi 1M lascia margine
per le sei celle ausiliarie rispetto al limite complessivo di 30M celle.
Il confronto generale mantiene 1M × 30. Il tentativo iniziale del solo
fixture dedicato a 1M più ausiliario è stato respinto correttamente dalla
revisione precedente. Nessuna osservazione incompleta viene accettata.

Le JOIN ripetute su finestre strette raggiungono 15,62 e 15,67 µs a 100k
contro 17,62. I profili larghi restano più costosi del riferimento; il
picco RSS del profilo largo 100k diminuisce da 8,719 a 8,641 MiB e
8,906 a 8,859 MiB contro 7,172. La prima query stretta a 100k richiede
ancora 6,789 e 9,656 ms contro 66,33 µs. Nel confronto generale le JOIN
con aggregazione e l'ordinamento non indicizzato mantengono vantaggi;
le JOIN variabili di tre tabelle raggiungono 92,83 e 130,42 µs contro
66,29. I carichi misti ordinari e il costo del checkpoint restano aperti.
Il controllo singolo 1 GiB consolidato presenta caricamento 5,491→7,774 s,
scansione 414,083→360,384 ms. Sono necessarie altre coppie per una
conclusione sulla distribuzione. L'ammissione del gate prestazionale
protetto resta inconclusiva per build macOS 26C91 rispetto a 26B131.

## Verifica finale e copertura

L'estrazione del solo membro di proprietà del writer è stata resa
esplicita in risposta alla diagnostica di analisi statica. Il manifesto
finale differisce dal misurato esclusivamente in
`src/catalog/paged_catalog_writer.cpp`. La [prova di identità](rank-lvalue-object-equivalence.log)
ricompila la stessa unità Release con gli stessi flag e dimostra
l'identità dell'intero oggetto Mach-O. Le misurazioni rimangono legate
al sorgente congelato esatto, e la compilazione finale riproduce il
codice macchina misurato. Il profilo ASan/UBSan definitivo passa 126/126
e il controllo del consumer installato. Il primo profilo ASan/UBSan
aveva già passato tutti i 126 test sul sorgente misurato.

La copertura con Apple Clang e strumenti LLVM 21 sul sorgente finale
passa 126/126 test, produce 143 profili e 49 rapporti separati per
eseguibile. Il [riesame dei rami e dei limiti residui](checked-coverage-residual-review.md)
riporta le singole funzioni, istanziazioni e condizioni non esercitate.
I [rapporti archiviati](checked-coverage-reports.tar.gz) conservano le
sintesi per eseguibile. Le due campagne del fuzzer ordinario con
LLVM 23.1.7 e ASan/UBSan completano 10.000 esecuzioni SQL e 906
paged-file, entro il budget. Il [fuzzing specifico del codec mode 2](counted-fuzz-summary.md)
completa altre 6.142 esecuzioni di mutazioni e oracoli indipendenti di
rank e conteggio, senza failure artifacts. Il relativo dominio è il
codec e i cammini raggiunti; restano distinti i contratti di recovery
e la qualificazione fisica.

Il rilancio Release sul sorgente definitivo passa nuovamente tutti i 126
test e il consumer installato. Tutti i 159 comandi di compilazione
Release corrispondono dopo normalizzazione del percorso della build,
e l'oggetto definitivo del writer compilato dal build integrato
conferma l'identica SHA-256 già osservata. Gli hash degli archivi
rigenerati sono riportati separatamente; l'identità byte per byte
riguarda l'unica unità di traduzione modificata, mentre ogni altro
percorso di produzione coincide con il manifesto misurato. L'analisi
statica completa di tutti i target nativi abilitati passa con LLVM
23.1.7 dopo la correzione. Il [ricalcolo offline finale](final-offline-validation.log)
verifica tutti i 715 campioni, con la matrice generale eseguita nel
worktree ricostruito del sorgente misurato esatto.

ThreadSanitizer passa tutti i 46 casi distinti dell'inventario finale,
compresa la fixture di formato, in 644,51 s e senza timeout o
diagnostiche di race. Il catalog writer termina in 39,86 s, il nuovo
caso rank in 1,13 s. Entrambi i profili finali Release e ASan/UBSan
passano 126/126 e i rispettivi consumer installati. Tutti i target
statici abilitati sono passati, così come i probe autonomi con
clang-tidy. Il risultato costituisce evidenza locale entro i casi
ammessi; le obbligazioni residue sono tracciate nei modelli e nel
rapporto di copertura.
