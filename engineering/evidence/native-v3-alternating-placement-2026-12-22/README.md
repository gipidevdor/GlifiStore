# Commit alternato, consolidamento row-backed, slot compatti e JOIN V3

Evidenza `GFS-EVID-NATIVE-V3-ALTERNATING-PLACEMENT-20261222`.
La campagna nativa del 22 dicembre 2026 parte dallo snapshot esatto
`d31846e04f5f00fac4b13ddeea11de848f3f4338`, conservato dal ramo
locale `codex/benchmark-archive-v3-narrow-text-durability-20261222`.
Il [manifesto della precedente campagna](../native-v3-narrow-text-durability-2026-12-22/candidate-source-sha256.txt)
identifica il sorgente produttivo di tale snapshot. I due worktree nativi
detached sono stati creati sotto `/private/var/tmp`, separatamente dal
checkout Documents sincronizzato. La revisione e la patch esatta consentono
di ricostruire il confronto seguendo [i comandi](commands.txt).
Apple M4 arm64, Mac16,3, 10 processori logici, 16 GiB RAM, macOS 27.3.1
(26C91), APFS e Apple Clang 21.0.0.
Il [manifesto candidato](candidate-source-sha256.txt) identifica
`94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34` (201 file).

La verifica isolata NEON è completata. Il pilot scalare dello slot
compatto ha superato la validazione offline con 75 osservazioni, cinque
profili e 840 righe statistiche. La prima matrice integrata ha verificato
355 osservazioni, 25 profili e 3386 statistiche, ma durante l'esecuzione
un altro workspace ha avviato un'analisi nativa. Le misurazioni temporali
sono state escluse dalla campagna accettata. Si conservano solo il
[riscontro del processo concorrente](competing-workspace.log) e la
[validazione degli oracoli](provisional-validator.log).

Il commit pubblicato `07b0ef413875d81167f2eb060b1f56134d8b42a4` integra il
sorgente produttivo verificato, con una modifica indipendente alla fixture
CMake della policy documentale. L'identità dei sorgenti C++ e delle fixture
native rimane esatta. Il [manifesto usato per le verifiche di qualità](quality-tested-source-sha256.txt)
ha impronta `04f57926016277dde7f2643fa6653fbb4afc85da6722b005a6cb05fea925e1dc`.
La [differenza della sola fixture CMake](quality-documentation-fixture.patch)
consente la ricostruzione esatta. La fixture documentale aggiornata ha
superato la [verifica separata](updated-documentation-fixture.log).

## Rapporto e riproducibilità

I risultati originali sono conservati nel commit locale immutabile `2444dcb36d17d19d6eddf77a39c21f186ceea48d`
del ramo `codex/benchmark-archive-v3-alternating-placement-20261222`.
Il sorgente archiviato è stato ricostruito e verificato contro il manifesto
`94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`.
Il [manifesto originale](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/SHA256SUMS) verifica i file prima della
rimozione dal checkout; i link identificano lo snapshot locale e saranno
accessibili dal remoto dopo la sua eventuale pubblicazione.

Recupero locale mediante Git.

```sh
archive_dir=$(mktemp -d "${TMPDIR:-/tmp}/glifistore-alternating.XXXXXX")
git show 2444dcb36d17d19d6eddf77a39c21f186ceea48d:engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-raw.jsonl.gz > "$archive_dir/paired-raw.jsonl.gz"
git show 2444dcb36d17d19d6eddf77a39c21f186ceea48d:engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-summary.csv > "$archive_dir/paired-summary.csv"
git show 2444dcb36d17d19d6eddf77a39c21f186ceea48d:engineering/evidence/native-v3-alternating-placement-2026-12-22/relative-slot-probe.csv > "$archive_dir/relative-slot-probe.csv"
```

- [Rapporto completo](results.md), [statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/paired-raw.jsonl.gz) e [validazione offline](validator.log).
- [Ambiente e identità sorgenti/binari](environment.json),
  [comandi](commands.jsonl), [esito](outcome.json),
  [manifesto precedente](prior-source-sha256.txt) e
  [manifesto candidato](candidate-source-sha256.txt).
- [Ricostruzione delle modifiche](candidate-source.patch.gz),
  [riproduzione](commands.txt), [impronte degli strumenti](tooling-sha256.txt),
  comandi di compilazione [precedenti](prior-compile-commands.json.gz) e
  [candidati](candidate-compile-commands.json.gz).
- [Sorgente della prova isolata del kernel](relative-slot-probe.cpp) e
  [misurazioni del kernel](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/relative-slot-probe.csv).
- [Release](release-tests.log), [fault storage](paged-fault.log), [smoke finale](repeated-smoke-validator.log), [qualificazione protetta](protected-qualification.log), [formato](format-check-final.log), [fixture documentale aggiornata](updated-documentation-fixture.log).
- [ASan/UBSan](asan-tests.log), [analisi statica](analyze-build.log.gz), [inventario race](tsan-inventory.log), [TSan](tsan-tests.log) e [coordinate](tsan-long-tests.log).
- [Policy documentale](documentation.log), [workflow](workflows.log), [Doxygen](doxygen-build.log), [pubblicazione locale](doxygen-publication.log), [retention](retention.log), [assurance](assurance.log) e [pulizia](cleanup.log).

Il protocollo appaiato alterna sorgente precedente e candidato per i
layout delta e consolidato e il riferimento SQL esterno sullo stesso host.
Input, impostazioni di durabilità, confini di misura e oracoli rimangono
comuni. Il rapporto riporta mediane dei singoli bracci, rapporti appaiati
e intervalli osservati. Latenze individuali, throughput, I/O, CPU, RSS
ed energia conservano i rispettivi confini di misura. I risultati di
questa campagna usano la piattaforma attestata nell'ambiente finale.

## Decisioni algoritmiche

### Installazione durevole alternata degli anchor

Il writer mantiene un anchor base già durevole, sincronizza il WAL
completo, installa le after-image e il successore nello slot di parità
della generazione, sincronizza main, ritira e sincronizza il WAL. Saltare
la seconda installazione del successore conserva un anchor indipendente
della base mentre il WAL costituisce l'autorità completa del redo.
La relazione col predecessore diventa parte esatta del RootSet, inclusi
estensione e modo. L'apertura stabile accetta due anchor uguali oppure
l'esatta coppia adiacente con parità corretta e sidecar esistente. Il
replay completo verifica l'autorità dell'anchor base o target, l'esatta
relazione del peer e il riuso autorizzato del predecessore. Ripara i due
slot nella sequenza che conserva sempre un'identità ammessa, poi ritira
il WAL. Ogni fallimento armato conserva il precedente esito indeterminato.
L'ammissione del WAL vuoto rinviata resta un'obbligazione pre-arm.

Per F frame di P byte, scrittura, validazione e replay conservano O(F·P)
lavoro/trasferimento e i limiti già stabiliti su immagini, crediti e
epoch. Il nuovo modo riduce da quattro a tre le richieste ordinarie full
sync per commit, elimina una scrittura anchor da 16 KiB, aggiunge al più
16 byte al suffisso del RootSet e mantiene lo spazio ausiliario costante
per i descrittori e nessuna nuova pagina. Il replay mantiene la
riparazione duale. I file e le transizioni in modalità zero conservano
la codifica e i controlli originari; la migrazione è esplicita e una
versione precedente rifiuta il nuovo modo raggiunto.
[ADR 0075](../../../docs/adr/0075-v3-alternating-durable-anchors.md) ·
[Modello](../../../docs/spec/models/v3-alternating-durable-anchors.md).

### Consolidamento logico della placement row-backed

Una tabella COLUMN/HYBRID con manifest fisico nullo, righe vive e
prefisso non completato può mantenere gli owner row-backed quando la
regola deterministica della placement continua a selezionarli. Il
checkpoint verificato appartiene all'esatto file e all'epoch registrato.
Il caso a freddo completa prima le verifiche di valori e chiavi. Il
witness privato conserva descrittore predecessore, schema, live count e
owner. Il commit riesamina la dipendenza sulla tabella, le quote del
catalogo e la decisione di placement. Solo dopo l'ammissione genera un
nuovo descrittore con revisione successiva e prefisso consolidato pari
al conteggio verificato, mantenendo tutte le identità, versioni, directory,
indici, pagine e overflow originari. Un writer disgiunto può avanzare il
catalogo; una modifica della tabella osservata invalida il witness.
Il consolidamento fisico e le richieste miste mantengono le preparazioni
ordinarie e un unico commit V3.

Per T tabelle così ammesse, il lavoro e l'output della placement sono
O(T) descrittori più i controlli, la visita metadata e l'aggiornamento
del catalogo. Il checkpoint freddo legge R righe, C colonne e B byte,
richiedendo O(RC+B) decodifica più validazione del grafo e delle chiavi,
inclusi i confronti O(R log R) del percorso composto non monotono.
Una volta ottenuto il witness, evita la rilettura, la materializzazione
e la riscrittura di righe, overflow e chiavi. Lo spazio aggiuntivo è O(T)
nei limiti di tabelle e frame; le forme non ammesse sostengono il costo
della selezione e poi quello della sostituzione ordinaria.
[ADR 0076](../../../docs/adr/0076-v3-retained-row-placement.md) ·
[Modello](../../../docs/spec/models/v3-paged-consolidation.md#retained-row-backed-placement).

### Slot relativi delle pagine row e controllo nativo

Per record con versione pari alla birth della pagina e RowId positivi
strettamente crescenti entro 65.535 dalla prima identità, il formato
ammette un prefisso da 32 byte e slot da sei byte. L'owner del locator
continua a verificare PageRef, slot, identità assoluta e versione. Il
prefisso da 24 byte e gli slot ordinari da 20 byte restano validi. Una
chiave fuori span converte la geometria privata se tutti i record
ammessi e il prossimo record rispettano l'estensione ordinaria. Altrimenti
chiude il prefisso relativo e riparte. La geometria compatta risparmia
14 byte per slot, con otto byte aggiuntivi per pagina. Cap dei record,
cap degli slot, codec dei valori e quote logiche restano invariati.

Per N record, R byte di payload e B byte di extent, la preparazione
richiede O(N+R) lavoro e un owner di pagina limitato, con conversione
geometrica O(1). Validazione/codifica O(B+N+R), accesso diretto O(1).
La frammentazione e il fallback mantengono il limite ordinario; nessun
formato disk è derivato dalla memoria di oggetti nativi.

Il controllo del modo relativo usa la stessa predicazione scalare e
NEON con una prima coordinata e la coda scalari. Un gruppo di otto
slot legge esattamente 48 byte con tre registri e ricava le lane u16 con
lookup di byte. Sottrazione saturante e confronto positivo qualificano
lunghezze e offset prima della somma, senza wrap, e la differenza
rispetta il limite `min(UINT16_MAX, UINT64_MAX - first_row)`. I confronti
tra lane adiacenti conservano ordine e contiguità attraverso i gruppi.
Il predicato restituisce l'estensione finale solo dopo ogni controllo;
il chiamante applica l'envelope/birth e il controllo separato dei trailing
byte. Il lavoro rimane O(N), con O(1) scratch, senza I/O o owner aggiuntivi.
[ADR 0077](../../../docs/adr/0077-v3-compact-row-page-slots.md) ·
[Modello](../../../docs/spec/models/v3-compact-row-page-slots.md#native-coordinate-validation).

### JOIN raggruppato e proiezioni di range costruiti

Per il terminale SUM/COUNT già ammesso su coppie complete, con al più
16 chiavi distinte, il matcher conserva l'ordine d'inserimento dei
rappresentanti e il numero di match ripetuti per chiave nella fase
corrente della topologia della mappa. Dopo l'intera JOIN riproduce con
la mappa nativa qualificata una sola lookup per chiave/fase raggiunta e
moltiplica il debito esatto per le ripetizioni. Solo un totale ammesso
stabilisce che ogni prefisso originario rientra nel budget; i limiti,
l'identità del rappresentante, gli overflow, le richieste di aggregato
e l'ordine dei gruppi conservano la semantica originaria. Una prova
respinta usa la normale collezione incontro per incontro dalla pair
stage completa, con il primo errore esatto.

Posto M il numero di match e G ≤ 16 il numero di gruppi, la cattura
aggiunge O(1) per match, con O(G²) contatori fissi. La collezione ammessa
richiede O(G² log(G+1)) confronti e O(G) nodi privati invece di
O(M log(G+1)) confronti e riletture. La cattura e l'owner delle coordinate
mantengono O(M) lavoro ed extent già ammessi. Un tentativo respinto ha
lo stesso replay limitato seguito dalla collezione ordinaria. Ogni
forma non qualificata conserva il percorso ordinario.

Per i range indipendenti ammessi, la costruzione già verificata può
usare il cursor fresco dell'owner esatto con il suo budget privato,
senza avanzare il cursor ordinario. La proiezione ammessa passa
una sola volta al proprietario di destinazione dopo il piano window
che verifica tutti i limiti e il debito. Per M righe selezionate, C lane
sorgente e W output, elimina O(MW) copia e un'allocazione intermedia,
con O(MC+MW) payload verificato e le quote preesistenti del range/cache.
Un tentativo rifiutato espone zero righe e zero addebiti SQL dal range
speculativo, poi attiva il percorso ordinario.
[Modello JOIN terminale](../../../docs/spec/models/v3-paged-joins.md#replay-only-changes-of-comparison-topology) ·
[Modello range](../../../docs/spec/models/v3-paged-joins.md#same-interval-reuse-after-a-cold-row-record-operand).

## Prova isolata NEON completata

Sul presente Apple M4 il sorgente C++23 del controllo compila con
`-O3 -DNDEBUG` e tutte le warning di progetto, senza target CPU fisso.
La prova separata usa gli stessi oracoli indipendenti sullo stream
unaligned, confrontando scalar e native contro extent e rigetti attesi.
Copre count 1–26, il cap di 776 slot, first RowId massimo e differenze
sparse massime, extent/trailing, confini tra gruppi e coda, lunghezze nulle
ed eccessive e coordinate duplicate, fuori dominio o non contigue.
Le due strategie superano tutti gli oracoli. Il probe attesta la modalità
Apple ARM64 NEON. Il binario separa i translation unit senza LTO, alterna
l'ordine di due rilevazioni per sette coppie e verifica il checksum di
ogni braccio. Ogni rilevazione processa `floor(1000000/N)` pagine costruite
e residenti, con N slot. La tabella riporta il tempo mediano in ns del solo controllo
degli slot. La misura esclude checksum envelope, I/O, decode, SQL e commit.

| Slot N | Scalare ns | NEON ns | Speedup mediano appaiato |
| ---: | ---: | ---: | ---: |
| 1 | 3,957 | 4,059 | 0,974× |
| 8 | 10,064 | 10,537 | 0,955× |
| 9 | 11,168 | 6,815 | 1,640× |
| 16 | 19,160 | 13,412 | 1,429× |
| 24 | 26,826 | 14,855 | 1,806× |
| 64 | 66,336 | 23,515 | 2,822× |
| 256 | 267,729 | 90,651 | 2,952× |
| 512 | 514,486 | 183,372 | 2,806× |
| 776 | 769,442 | 279,050 | 2,758× |

Le pagine fino a otto slot percorrono il ramo scalare in entrambe le
strategie; la differenza osservata è inferiore a 0,5 ns. Il beneficio
isolato oltre 64 slot è 2,76–2,95× per il controllo delle coordinate.
Il campione riusa residenti le pagine e misura il margine del kernel;
i guadagni su letture SQL e trasferimenti richiedono la matrice integrata.
Il kernel e il relativo header della prova hanno rispettivamente SHA-256
`24fe25bfce110b6a1c6f766d0f5c4b64b6a5f71b586cb1d432c951a5e3a3637e` e
`3a434b402c7b36dad531f04928b86e6ddd3ef61e7bc21ea94168b9c2e710cbff`.

Riprodurre dal worktree candidato, con `CAMPAIGN` directory dell'evidenza
e `SCRATCH` directory nativa temporanea già esistente.

```sh
xcrun clang++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Werror \
  -Wconversion -Wshadow -Wold-style-cast -Wimplicit-fallthrough \
  -Werror=unused-result -Iinclude -Isrc src/platform/relative_row_slots.cpp \
  "$CAMPAIGN/relative-slot-probe.cpp" -o "$SCRATCH/relative-slot-probe"
"$SCRATCH/relative-slot-probe" > "$SCRATCH/relative-slot-probe.csv"
```

Il [sorgente del probe](relative-slot-probe.cpp) e le
[63 rilevazioni appaiate](https://github.com/gipidevdor/GlifiStore/blob/2444dcb36d17d19d6eddf77a39c21f186ceea48d/engineering/evidence/native-v3-alternating-placement-2026-12-22/relative-slot-probe.csv) sono conservati insieme agli identificatori del sorgente e al manifesto candidato.

## Risultati integrati e qualità

Lo [smoke finale](repeated-smoke-validator.log) ha verificato 40 osservazioni,
otto profili e 986 statistiche. Il [validatore finale](validator.log)
ha verificato 355 osservazioni, 25 profili e 3386 statistiche e le
identità di sorgenti e strumenti. L'ammissione ai carichi protetti
è [inconcludente](protected-qualification.log), con codice di uscita 2,
perché la build 26C91 differisce dall'host nativo fissato 26B131.
Il confronto ordinario appaiato usa entrambi i sorgenti sullo stesso
host e conserva la distinzione tra questa evidenza e l'ammissione protetta.

I valori di tabella sono mediane separate per braccio. Per i profili a
più osservazioni, i rapporti appaiati e l'intervallo osservato sono nel
[rapporto completo](results.md). Il profilo TEXT da 1 GiB usa una singola
coppia per layout e un controllo separato da 32 MiB.

| Confine misurato | Delta, prima → dopo | Consolidato, prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Commit e checkpoint, 1 M × 30 | 608,797 → 576,305 ms | 618,505 → 583,470 ms | 115,333 ms |
| Estensione main, 1 M × 30 | 143,344 → 129,797 MiB | 273,281 → 259,734 MiB | 89,723 MiB |
| Picco RSS, 1 M × 30 | 14,578 → 14,703 MiB | 15,078 → 15,250 MiB | 11,844 MiB |
| Reopen, 1 M × 30 | 0,377 → 0,381 ms | 0,391 → 0,377 ms | 1,036 ms |
| COUNT ripetuto P50, 1 M × 30 | 1,291 → 1,292 µs | 1,375 → 1,417 µs | 23.615,208 µs |
| Writer con checkpoint, 7 lettori + 1 writer | 57,51 → 85,91 op/s | 61,59 → 81,28 op/s | 230,18 op/s |
| Read P99, profilo misto | 544,333 → 586,292 µs | 676,834 → 643,125 µs | 125,083 µs |
| UPDATE singolo, 1.000 righe, commit e checkpoint P50 | 16,315 → 10,706 ms | 15,489 → 11,196 ms | 10,974 ms |
| Range TEXT ordinato P50, 10.000 righe | 70,605 → 67,333 µs | 70,542 → 67,084 µs | 17,605 µs |
| JOIN raggruppato P50, 100.000 righe | 30,363 → 25,639 ms | 31,940 → 27,417 ms | 23,761 ms |
| JOIN a tre tabelle P50, 100.000 righe | 123,333 → 108,417 µs | 206,292 → 189,750 µs | 46,709 µs |
| Caricamento completo, TEXT 1 GiB | 4,992 → 4,826 s | 16,333 → 8,411 s | 7,353 s |
| Consolidamento, TEXT 1 GiB | — | 8,013 → 0,661 s | — |
| Lettura con reopen e verifica, TEXT 1 GiB | 0,446 → 0,444 s | 0,429 → 0,411 s | 0,422 s |
| Estensione main, TEXT 1 GiB | 1.287,000 → 1.287,000 MiB | 2.570,000 → 1.288,500 MiB | 1.028,250 MiB |
| Scritture attribuite, TEXT 1 GiB | 4.881,500 → 4.864,988 MiB | 9.755,875 → 4.885,125 MiB | 2.082,078 MiB |

Il throughput del writer misto incrementa del 49,4% e 32,0% tra le
mediane. Il consolidamento row-backed riduce del 91,8% il tempo della
sola consolidazione in questa osservazione, dimezzando estensione e
scritture attribuite consolidate. Il passo completo resta soggetto al
costo dei commit di ogni partizione. Le query miste e l'I/O di massa
mantengono un divario dal riferimento. Diversi controlli di lettura,
tra cui P99 misto delta e SUM iniziale consolidato, registrano un aumento;
il picco RSS al milione cresce leggermente in entrambi i layout. La
misura da 1 GiB non stabilisce un'intera distribuzione di latenza.
I valori di CPU, energia, memoria, I/O e distribuzioni complete rimangono
nel rapporto, nel CSV e negli oggetti grezzi. Il monitor campionato ogni
dieci secondi ([log](final-contention-monitor.log)) non ha rilevato altri
processi di compilazione o pubblicazione durante la campagna finale.

Le verifiche integrate Release e ASan/UBSan hanno superato 113 test
ciascuna. La verifica ThreadSanitizer ha superato tutti i 35 casi distinti
dell'inventario della concorrenza in due selezioni, rispettivamente 32 e 4
casi con la fixture di formato ripetuta. I tre casi mirati più lunghi
(paged execution, ranking e group coordinates) sono terminati in 58,40,
43,79 e 46,74 s entro i timeout originari. Il target di analisi statica di
tutti i componenti abilitati è terminato con esito positivo (LLVM 23.1.7).
La fixture documentale modificata nel commit parallelo ha superato la
verifica separata. Il test di fault del commit alternato verifica tre
sincronizzazioni armate (una sul main e due sul WAL), con 13 cutpoint,
riparazione e retry.

Gli oracoli nativi includono la codifica indipendente dei due modi di
anchor, il passaggio da mirrored ad alternating, la relazione esatta
del predecessore, i cut di installazione, sync, recovery e retirement,
nonché gli snapshot registrati e la corruzione del peer. Per la placement
row-backed verificano le identità dei riferimenti conservati, le versioni,
il reopen a freddo, i conflitti e interleaving disgiunti, le richieste
miste e il fault di pubblicazione. Gli slot relativi verificano codifica,
limiti, fallback sparse, vecchio modo e letture con owner; la fixture
NEON confronta tutte le lane e i confini. La fixture GROUPED JOIN esercita il budget esatto di 10 milioni,
la topologia variabile con collisioni e match duplicati e
l'accettazione/rifiuto al confine del budget. Le fixture
ordinarie di range, overflow, NULL, snapshot, paginazione e work/error
admission rimangono parte della verifica integrata.

## Rischi residui

Il taglio di una sincronizzazione full è una proprietà del protocollo;
i tempi e le scritture attribuite a processo devono essere misurati come
confini distinti. La tenuta fisica in mancanza di alimentazione e la
qualificazione del dispositivo non sono stabilite dagli oracoli di fault.
La transizione di placement dipende dal checkpoint dell'owner esatto e
non evita la verifica fredda. Slot e SIMD restano vincolati dai cap
esistenti e dallo span; input frammentati e corti mantengono i fallback.
La misura del kernel non stima I/O, latenza SQL o RSS di processo.
Il replay della topologia dipende dalla libreria mappa qualificata e
copre solo la forma terminale ammessa: la pair stage e le forme generali
restano soggette ai loro limiti preesistenti. Le evidenze appaiate sono
specifiche al Mac e al riferimento misurati. Errori logici, fallimenti
fisici, correttezza, latenza, RSS e durabilità sono obbligazioni separate.
DAL, indipendenza della verifica, copertura strutturale e qualifica
degli strumenti rimangono aperti.
