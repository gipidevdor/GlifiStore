# V3 validazione dei predicati, retirement differito, indici composti e pipeline JOIN

Evidenza `GFS-EVID-NATIVE-V3-BOUNDED-PREDICATE-20261223`.
La revisione precedente è il checkpoint locale completo
`e4eaa61778a197b414dfc7f7d25bacf2b0c3286d`.
Il [manifesto di produzione precedente](prior-source-sha256.txt) comprende 206
percorsi con SHA-256 `0777269b821044a4e739d8867f68c2204a97fa4cebc7f7afa842f8ff6aaa2ffb`.
Il [manifesto candidato](candidate-source-sha256.txt) comprende gli stessi percorsi,
SHA-256 `21e5c1172b0c652d042e85d1b614a1a5b237b307006d414f65f5f49db6be5854`.
Il [manifesto di verifica esteso](candidate-verification-source-sha256.txt) comprende
296 percorsi, SHA-256 `513d6242adec3a897b10ff4405adf64d42e31099e609dd06aa18b3e2d4615482`.
La [patch integrale](candidate-source.patch.gz) applicata al checkpoint ricostruisce
entrambi gli inventari, secondo la [ricostruzione verificata](source-reconstruction.log).

## Raffinamenti attuati

- [ADR 0097](../../../docs/adr/0097-v3-installed-redo-retirement.md) e
  [modello del retirement](../../../docs/spec/models/v3-installed-redo-retirement.md).
  Il profilo deferred esistente può rendere visibile un successore installato e
  interamente sincronizzato conservando il record redo ordinario o il marker
  di intent. Un checkpoint o il writer successivo ritira il record. I record
  compatibili di modo 1 condividono il prefisso limitato esistente. Persistono
  tutte le barriere home richieste dal modo ammesso e il recupero del formato V3.
  La qualifica fisica e il comportamento in caso di perdita di dati dopo una
  sincronizzazione attestata restano obblighi di qualifica separati.
- [ADR 0098](../../../docs/adr/0098-v3-pair-index-refinement.md) e
  [modello dell'indice composto](../../../docs/spec/models/v3-pair-index-refinement.md).
  Unificata la mutazione privata dei nodi B+tree per il dominio BIGINT e la
  coppia BIGINT. Il DELETE di una singola coppia ammessa conserva il percorso
  ordinario del predicato e delle prove del predecessore, poi copia i cammini
  della directory e dell'indice. I lookup riusano il binding e i nodi verificati
  entro il medesimo owner; dopo una scansione completa un intervallo di assenza
  verificato può rispondere ad altre ricerche nel medesimo intervallo.
- [ADR 0099](../../../docs/adr/0099-v3-bounded-predicate-validation.md) e
  [modello dei predicati](../../../docs/spec/models/v3-bounded-predicate-validation.md).
  Una storia di UPDATE primari con chiave immutabile conserva fino a 64 chiavi
  osservate, incluse le assenze enumerate negli intervalli ammessi. L'autorità
  di commit verifica le versioni delle righe, i valori, i nuovi eventuali match
  e il limite di lavoro effettivo nella generazione corrente. Le pubblicazioni
  raggruppate richiedono predicati disgiunti, con almeno una sostituzione per
  tabella. Gli altri casi conservano la validazione della tabella.
- [Pipeline relazionali](../../../docs/spec/models/v3-paged-joins.md#independent-pair-pipelines-i).
  Gli operatori indipendenti INNER e CROSS JOIN su sorgenti BIGINT dense
  possono utilizzare coordinate di coppia e conservare i proprietari dei figli
  annidati fino al consumo. L'ammissione limita profondità, lavoro e memoria
  mantenendo l'ordine del matcher e il contratto di ripiego. Una sorgente
  piccola, immutabile e verificata può essere presa in prestito dal binding
  esatto evitando la copia delle righe dense.

## Qualificazione nativa

Mac Apple M4 arm64, macOS 27.3.1 (26C91), 16 GiB. La suite Release finale
supera 129/129 casi e il consumer installato. I test includono i buchi riempiti
prima del commit, la disgiunzione degli intervalli, le versioni ABA, i limiti di
lavoro e cardinalità, il fallback del gruppo, la riapertura, i tagli I/O, le
mutazioni di nodi della coppia e le pipeline annidate. La qualificazione
prestazionale protetta è inconclusiva per la build macOS richiesta 26B131.

Il profilo ASan/UBSan finale supera 129/129 casi e il consumer installato.
L'analisi statica su tutti i target abilitati supera i controlli C++23 e LLVM
23.1.7. Il profilo di copertura passa 129/129 test, con 146 profili attribuiti
correttamente a 49 ambiti eseguibili separati. La revisione del diff conserva
336 registrazioni per file e binario, 1.084 registrazioni di funzioni modificate
per ambito e 2.445 registrazioni di rami modificati con almeno una direzione
a conteggio zero. Nove esportazioni dettagliate coprono i file mappati negli ambiti
rilevanti; gli header senza mappatura sono esplicitati. Gli ambiti condividono
sorgenti e non forniscono una percentuale globale di copertura o una pretesa
MC/DC. I [rapporti](coverage-reports.tar.gz) e le tabelle dettagliate sono
conservati con i comandi e l'esatta identità dei sorgenti.

Il [fuzzing nativo](checked-fuzz-summary.md) ha completato 10.000 input SQL e
563 input paged-file, con sei controlli conservati per prefisso differito e
indice composto, senza artefatti d'errore o diagnostiche dei sanitizer.
La prova finita COW estesa raggiunge 291 stati e 740 transizioni; i test
nativi verificano anche le sequenze di sincronizzazione dei trasporti
ordinario, COW, mirrored e sealed e il checkpoint del record installato.
Le due schedulazioni supplementari ThreadSanitizer usano 1.000 righe per
ciascuna di due tabelle, otto writer e 32 UPDATE su intervalli. Entrambe
completano quattro generazioni UPDATE, zero conflitti e oracoli completi
dopo riapertura. Il profilo stale comprende anche otto generazioni di
mutazioni strutturali indipendenti. Nessuna osservazione temporale
strumentata viene accettata come prestazione Release.

La suite ThreadSanitizer integrata completa 49/49 casi senza diagnostiche di race.
Prima di accettare le misure, tutti i profili di compilazione e verifica sono
terminati. Dopo le misure, le identità degli archivi Release e dei manifesti
precedente e candidato coincidono con quelle iniziali.

## Archivio delle misure

La campagna storica completa è conservata nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md) `189874f1e7c71f7783b82c4f9c540b000d3f7851`. I tredici file di osservazioni e statistiche sono recuperabili da quel commit. I rapporti, i sorgenti dei probe, i comandi e le evidenze di correttezza rimangono in questo checkout.

## Risultati comparativi

Il [rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/results.md) contiene 621 osservazioni accettate,
di cui 355 nella matrice generale, 45 bulk, 96 predicati, 27 indici composti,
90 JOIN e 8 controlli diagnostici supplementari del carico delta da 1 GiB.
La matrice generale rispetta i 25 profili, con 3.386 righe statistiche
ricalcolate indipendentemente. Il confronto non modifica i limiti o i gate
protetti. I profili opzionali conservano i propri confini di misura.

| Operazione | Precedente | Candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 100k × 30, acknowledgement bulk deferred (ms) | 83,092 | 75,313 | 8,566 |
| 1M × 30, commit e checkpoint bulk COW deferred (ms) | 570,40 | 561,88 | 154,75 |
| Due tabelle da 100k, otto writer, intervalli, UPDATE/s con checkpoint | 76,00 | 367,52 | 254,43 |
| Stesso profilo con mutazioni indipendenti, UPDATE/s | 62,11 | 218,63 | 206,99 |
| Lookup coppia 100k, hit distinti (µs) | 27,604 | 15,709 | 7,104 |
| Lookup coppia 100k, primo miss (ms) | 13,245 | 5,722 | 0,0077 |
| Lookup coppia 100k, miss successivo (µs) | 12.663 | 1,625 | 5,084 |
| JOIN ampio delta a tre tabelle 100k, warm (ms) | 112,357 | 83,902 | 30,313 |
| JOIN ampio consolidato a tre tabelle 100k, warm (ms) | 117,917 | 89,418 | 30,313 |
| Matrice ordinaria, 1M × 30, carico delta (righe/s) | 356.852 | 350.472 | 312.022 |
| Matrice ordinaria, 1M × 30, commit e checkpoint delta (ms) | 602,433 | 579,702 | 113,753 |

Il [rapporto bulk](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/bulk-retirement-results.md) distingue acknowledgement e
checkpoint: a 1M il vantaggio rispetto alla versione precedente non è
sistematico nelle coppie (rapporto durevole 1,023 per COW deferred). I marker
COW conservano 160 B di sidecar contro 187.248.256 B per il redo ordinario
differito. Le scritture attribuite in quell'intervallo scendono da 547,191
MiB nel profilo ordinario a 368,617 MiB nel profilo COW; il commit bulk resta
costoso rispetto al motore di riferimento.

Nel [rapporto dei predicati](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/predicate-results.md), ciascun UPDATE sostituisce
tre righe e osserva anche tre assenze. Tutti i 48 campioni candidati con
e senza mutazioni indipendenti completano senza conflitto. A 100k con otto
writer il rapporto appaiato group-COW è 4,088 rispetto al precedente con
cardinalità stabile, e 2,494 con variazioni indipendenti; il profilo group-
deferred raggiunge rispettivamente 1,479 e 1,063 volte il throughput del
riferimento. Il picco RSS è 15,06 e 15,33 MiB rispetto a 10,00 e 10,02.
Il singolo writer mantiene un divario di throughput.

Nel [rapporto composto](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/pair-results.md), a 100k il file dopo le mutazioni
scende da 25,391 a 17,063 MiB e le scritture attribuite da 90,520 a 65,770 MiB.
Il commit DELETE aumenta da 48,485 a 54,107 ms per il censimento
conservativo. La variazione del picco RSS è da 14,141 a 14,359 MiB.
Il primo miss continua ad attraversare la directory prima di poter riusare
la prova. Le mutazioni che modificano la chiave seguono ancora il percorso
di ricostruzione.

Il [rapporto JOIN](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/join-pipeline-results.md) registra su 100k righe e otto
interrogazioni ampie le scritture temporanee da 203,313 a 105,313 MiB in
entrambi i layout. Il picco RSS delta da 18,641 a 18,469 MiB e consolidato da
18,859 a 18,641 MiB rimane sotto i 20,375 MiB del riferimento. La latenza
warm del carico selettivo consolidato riaperto resta 13,550 ms.

La matrice ordinaria registra 88,77/90,77 scritture miste al secondo nei
layout delta/consolidato contro 250,06. Il carico 1M × 30 consolidato arriva
a 348.782 righe/s, il commit e checkpoint a 593,037 ms e il file a 240,500 MiB.
Il picco RSS è 15,141/15,719 MiB contro 11,812. Il JOIN analitico ordinario
insieme agli altri operatori riduce il picco RSS da 37,438 a 28,797 MiB in
delta e da 37,688 a 29,141 MiB in consolidato, contro 26,562 MiB.
La sola coppia standard del carico 1 GiB delta misura 4,366→7,410 s; la
[diagnostica aggiuntiva](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-results.md) su quattro coppie
alternate restituisce un rapporto appaiato 0,997 per il carico totale,
con volume di scrittura identico in ogni coppia. La regressione iniziale
non si riproduce sistematicamente; il costo della sincronizzazione resta
variabile.

Restano aperti generalizzazione delle mutazioni composte e degli indici
secondari, validazione di SELECT e predicati non limitati, group commit
arbitrario, checkpoint prima del trasferimento home, registro persistente
del retirement, pianificazione basata sui costi, operatori vettoriali
generali, consolidamento variabile e adattivo in background e qualifica
fisica della durabilità. I gate di rilascio rimangono aperti.
