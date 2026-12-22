# V3 redo compatto e riuso delle strategie tipizzate

Evidenza `GFS-EVID-NATIVE-V3-COMPACT-REDO-REUSE-20261222`.
La campagna del 22 dicembre 2026 confronta il sorgente esatto della
precedente iterazione alternating-placement, al commit pubblico
`d973c77872e37b33c91cf4a1df7c26ce1989d955` (manifesto SHA-256
`94992fe0b7588f79dbf2e74657d648c0ed4060dcc0ef48d5aad50609e271bf34`).
Il candidato integra il riuso delle geometrie compatte, degli owner
controllati, delle rappresentazioni tipizzate e delle celle in prestito.
I worktree nativi separati risiedono sotto `/private/var/tmp` sul Mac
Apple M4, arm64, Mac16,3, 10 processori logici, 16 GiB RAM,
macOS 27.3.1 (26C91), APFS e Apple Clang 21.0.0.

Il [manifesto candidato](candidate-source-sha256.txt) identifica
`7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`. I due bracci sono costruiti dalla medesima revisione con
configurazione Release e dipendenze equivalenti. Il
[rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/results.md) comprende le mediane per braccio, rapporti
appaiati, intervalli osservati, CPU, RSS, energia, tempi, I/O e distribuzioni.
Il monitor campiona i processi nativi di costruzione durante la misura.

## Rapporto e riproducibilità

I risultati originali sono conservati nel commit pubblico immutabile
`b8a1b470f6a4288131d9521fc84cdfb6b6864d5b`. Il [manifesto originale](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/SHA256SUMS)
verifica l'identità delle osservazioni appaiate e dei due probe BIGINT
prima della rimozione dal checkout. Le prove di correttezza, i sorgenti,
i comandi e i log restano nel record corrente.

Recupero locale mediante Git.

```sh
archive_dir=$(mktemp -d "${TMPDIR:-/tmp}/glifistore-compact-redo.XXXXXX")
git show b8a1b470f6a4288131d9521fc84cdfb6b6864d5b:engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-raw.jsonl.gz > "$archive_dir/paired-raw.jsonl.gz"
git show b8a1b470f6a4288131d9521fc84cdfb6b6864d5b:engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-summary.csv > "$archive_dir/paired-summary.csv"
git show b8a1b470f6a4288131d9521fc84cdfb6b6864d5b:engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-encoder-probe.csv > "$archive_dir/primary-bigint-encoder-probe.csv"
git show b8a1b470f6a4288131d9521fc84cdfb6b6864d5b:engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-slot-probe.csv > "$archive_dir/primary-bigint-slot-probe.csv"
```

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/results.md), [CSV completo](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/paired-raw.jsonl.gz), [validatore](validator.log),
  [esito](outcome.json) e [ambiente](environment.json).
- [Manifesto precedente](prior-source-sha256.txt), [manifesto candidato](candidate-source-sha256.txt),
  [patch esatta](candidate-source.patch.gz), [comandi](commands.txt),
  [comandi effettivi](commands.jsonl), [strumenti](tooling-sha256.txt),
  [compilazione precedente](prior-compile-commands.json.gz) e
  [compilazione candidata](candidate-compile-commands.json.gz).
- [Slot BIGINT, sorgente](primary-bigint-slot-probe.cpp) e [CSV](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-slot-probe.csv),
  [encoder BIGINT, sorgente](primary-bigint-encoder-probe.cpp) e [CSV](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-encoder-probe.csv),
  [comandi dei probe](primary-bigint-probes-commands.txt) e [impronte](primary-bigint-probes-sha256.txt).
- [Pilot WAL](root-pilot-validator.log), [test isolati](root-pilot-tests.log),
  [identità pilot](root-pilot-source-sha256.txt), [patch produttiva isolata](root-pilot-source.patch.gz), [smoke finale](smoke-validator.log),
  [monitor nativo](contention-monitor.log) e [qualificazione protetta](protected-qualification.log).
- [Release](release-tests.log), [ASan/UBSan](asan-tests.log), [analisi statica](analyze-build.log.gz), [inventario race](tsan-inventory.log), [TSan](tsan-tests.log) e [coordinate](tsan-long-tests.log).
- [Format](format.log), [policy documentale](documentation.log), [workflow](workflows.log), [Doxygen](doxygen-build.log), [pubblicazione locale](doxygen-publication.log), [retention](retention.log), [assurance](assurance.log) e [pulizia](cleanup.log).

## Decisioni algoritmiche

### Compattazione dei frame residenti del WAL

La precedente sperimentazione con scritture sparse conservava l'estensione
logica del WAL e non riduceva l'allocazione APFS. La nuova modalità
utilizza una sequenza consecutiva di frame con lunghezza memorizzata
nell'header. In ciascun frame si trasferiscono il prefisso di 24 byte,
l'header di pagina di 64 byte e il payload dichiarato. L'originale encoder
ha già validato il suffisso nullo canonico. Il recovery ricostruisce quel
suffisso e applica tutti i controlli originari di pagina, frame, ordine,
identità, destinazioni e footer sul frame logico completo. L'header lega il
modo e l'estensione memorizzata con il proprio CRC. Il footer lega l'header
compatto e la sequenza logica di frame ricostruiti.

La decisione è privata, dopo l'ammissione completa originale di immagini,
risorse, destinazioni e transizione di root. Solo un piano residente
immutabile con due fino a 32 frame, target alternato e risparmio di almeno
una pagina può scegliere il modo compatto. La quota logica dei frame interi
resta valida sia nel commit sia nel recovery. Si mantengono le tre richieste
di sincronizzazione full e l'ordine di armamento, sincronizzazione WAL,
installazione main/anchor, retirement e pubblicazione. Il WAL completo
conserva l'esatta autorità di replay. Le immagini main, le pagine e gli
anchor non cambiano formato. Un reader precedente può rifiutare un WAL
non vuoto con il nuovo modo.

La verifica indipendente aggiunge al più 33 offset verificati per il modo
compatto. Il writer prende in prestito i prefissi dei dati già residenti;
non copia intere immagini. Per F frame e P byte per pagina, preparazione e
recovery restano O(F·P) lavoro, selezione O(F) letture di header e memoria
aggiuntiva limitata. Il recovery ricostruisce una pagina alla volta entro
l'estensione ammessa. L'ordinario percorso a frame pieni rimane per le
immagini dense, il piano scratch-backed e le forme oltre soglia.

I test indipendenti confrontano l'intero stream di byte usando il checksum
logico di riferimento, leggono frame con payload vuoto, pieno e variabile,
verificano header, modalità, quota logica, lunghezze malformate, CRC,
corruzioni e incompletezza, tagli parziali su header/frame/footer e home/anchor,
recovery con peer alternato esatto e predecessore riusato lacerato.
Le forme staged e quelle con risparmio troppo piccolo mantengono i byte
ordinari. [ADR 0078](../../../docs/adr/0078-v3-compact-resident-wal.md) ·
[Modello](../../../docs/spec/models/v3-compact-resident-wal.md).

La prova preliminare isolata del WAL ha validato 45 osservazioni, tre
profili e 828 statistiche. Nella forma a 1.000 righe, la mediana delle
scritture attribuite diminuisce da 229,516 a 156,078 MiB (delta) e da
229,992 a 156,469 MiB (consolidato), con rapporti appaiati 0,6801 e
0,6803. Le mediane dei commit rimangono vicine, mentre il P99 UPDATE mostra
rapporti appaiati 1,128 e 1,156. Il controllo isolato motiva la verifica
integrata di latenza, RSS e occupazione. Le misure grezze del pilot sono
superate dalla campagna finale. L'identità del sorgente isolato è
`4e4883a5f8bb756b563871c880b6e9159cb3800266882012e2b8e5b0c93e406e`.

### Validazione degli indici BIGINT a geometria fissa

La rappresentazione inline già esistente dispone N chiavi BIGINT da otto byte dopo una directory di slot da 12 byte nelle foglie o 20 byte nei rami. Il nuovo controllo verifica l'estensione esatta `24 + N × (S + 8)`, ogni offset e lunghezza, gli identificatori di riga o i riferimenti qualificati dei figli e l'ordine strettamente crescente delle chiavi signed. Il dominio completo `INT64_MIN…INT64_MAX` rimane ammesso. Sulle foglie native Apple ARM64 con almeno cinque elementi, il primo controllo scalare stabilisce il prefisso, gruppi NEON di quattro slot verificano i campi little-endian e l'ordine signed anche tra gruppi, e la coda incompleta resta scalare. I rami e le foglie più brevi usano la geometria fissa scalare. La ricerca nel nodo già verificato accede direttamente alla posizione della chiave in O(log N).

Ogni prova negativa torna alla scansione ordinaria del nodo dall'inizio. Questa mantiene il primo errore osservabile, anche in presenza di più campi corrotti, e non salta alcuna lettura esterna o callback. Gli altri tipi, le chiavi TEXT esterne e la loro verifica conservano il percorso ordinario. La validazione richiede O(N) tempo, O(1) memoria aggiuntiva e nessun I/O aggiuntivo; prova negativa e percorso ordinario costano al massimo due traversali limitati del nodo. N è al massimo 814 nelle foglie e 582 nei rami. La vista resta legata a riferimento, identità, schema, tipo e colonna esatti e alla vita dell'immagine immutabile.

Il microbenchmark finale su Apple ARM64 contiene 168 coppie, sette per ruolo e cardinalità, con 91.597.730 invocazioni temporizzate verificate. Gli offset e gli identificatori corrotti sono inoltre sottoposti all'oracolo differenziale scalare/NEON. Ogni input usa un disallineamento di un byte. I tempi riportati sono le mediane per invocazione; il rapporto è la mediana dei rapporti delle coppie.

| Nodo e cardinalità | Scalare (ns) | Strategia finale (ns) | Rapporto finale/scalare |
| --- | ---: | ---: | ---: |
| Foglia, 2 | 2,9 | 3,4 | 0,995× |
| Foglia, 5 | 5,7 | 4,3 | 0,751× |
| Foglia, 8 | 7,0 | 7,2 | 1,034× |
| Foglia, 9 | 7,7 | 6,2 | 0,813× |
| Foglia, 32 | 23,0 | 18,8 | 0,814× |
| Foglia, 256 | 186,1 | 167,2 | 0,897× |
| Foglia, 814 | 562,1 | 538,6 | 0,957× |
| Ramo, 3 | 4,8 | 5,3 | 1,091× |
| Ramo, 256 | 331,1 | 333,6 | 1,008× |
| Ramo, 582 | 727,4 | 735,7 | 1,011× |

Il controllo breve a otto slot rileva un costo aggiuntivo di circa 0,2 ns nella strategia finale. I rami adottano la validazione scalare a geometria fissa, scelta dopo che il prototipo NEON a due slot aveva mostrato un rapporto sfavorevole di circa 1,12–1,16× nei rami ampi durante l'esplorazione. Quella variante è stata rimossa e le misure preliminari sono state sostituite dalle coppie finali. Le misure del kernel isolano la validazione dei campi, senza assimilare questi nanosecondi alla latenza SQL o di I/O.

### Preparazione diretta delle immagini BIGINT

Il pianificatore di inserimento e cancellazione possiede già vettori tipizzati di chiavi signed con RowId o riferimenti di figli. Il codec ora prende in prestito direttamente questi elementi per emettere un'immagine privata. Vengono eliminate tre strutture temporanee del preparatore (vettore di `Value`, vettore di entry e vettore di riferimenti ai figli) e le conversioni ripetute del tipo scalare. Il controllo comune di binding e capienza, la verifica del target prima dell'ordine e la verifica dell'estensione residua per ogni entry mantengono la precedenza dei diagnostici. Gli offset, le lunghezze, le coordinate e le chiavi vengono scritti little-endian nella rappresentazione inline esistente, poi il normale encoder sigilla l'immagine e il checksum. Il WAL riceve esattamente le medesime pagine, senza nuovi formati né autorità di pubblicazione.

Per N elementi copiati, il costo necessario resta O(N) e un payload di pagina limitato. L'encoder tipizzato richiede O(1) memoria ausiliaria oltre al payload, escludendo i vettori del percorso e le immagini già necessari al piano. Le allocazioni residue conservano l'esito di limite e restano private fino alla pubblicazione transazionale.

Il microbenchmark confronta la strategia diretta con il codec BIGINT generico con ricostruzione delle strutture temporanee, sia costruite per ogni chiamata sia riutilizzate. Sono state registrate 84 coppie alternate, sette per ruolo e cardinalità, e **589.554 immagini temporizzate confrontate byte per byte** con l'immagine generica. Il confronto integrale di ciascuna immagine avviene dopo il termine della relativa misura temporale. I tempi comprendono la codifica e il checksum, senza scritture su file.

| Nodo e cardinalità | Generico con allocazione (µs) | Generico con buffer riutilizzati (µs) | Diretto (µs) | Rapporto diretto/generico con allocazione |
| --- | ---: | ---: | ---: | ---: |
| Foglia, 2 | 1,39 | 1,32 | 1,29 | 0,928× |
| Foglia, 8 | 1,53 | 1,46 | 1,31 | 0,858× |
| Foglia, 64 | 2,89 | 2,84 | 1,48 | 0,512× |
| Foglia, 256 | 8,58 | 9,68 | 2,10 | 0,245× |
| Foglia, 814 | 22,31 | 23,13 | 3,92 | 0,177× |
| Ramo, 2 | 1,39 | 1,32 | 1,29 | 0,929× |
| Ramo, 64 | 2,94 | 2,87 | 1,61 | 0,549× |
| Ramo, 256 | 7,74 | 7,67 | 2,63 | 0,340× |
| Ramo, 582 | 16,02 | 16,04 | 4,37 | 0,273× |

Sulle pagine piene il guadagno isolato è di circa 5,7× per la foglia e 3,7× per il ramo. Le misure con due elementi includono il costo fisso della codifica di pagina e danno un controllo delle cardinalità ridotte. Le prove del codec confrontano inoltre i byte e il primo diagnostico su chiavi estreme, duplicati, inversioni, target non validi, altezze e capienza concorrenti. Il confronto end-to-end tra sorgenti effettivi resta affidato alla campagna nativa accoppiata, separando gli effetti di scansione, mutazione e durabilità.

**Riproducibilità.** `primary-bigint-slot-probe.cpp` e il [CSV archiviato](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-slot-probe.csv) contengono l'oracolo e le osservazioni finali della validazione. `primary-bigint-encoder-probe.cpp` e il [CSV archiviato](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/primary-bigint-encoder-probe.csv) contengono l'oracolo esatto e le osservazioni finali di codifica. La compilazione utilizza `xcrun clang++`, C++23, `-O3 -DNDEBUG` e i warning del profilo nativo. Il probe di codifica compila il codec corrente e collega le librerie storage/foundation del sorgente prior per condividere esattamente il motore di pagina sottostante. Comandi e impronte di sorgenti, librerie, eseguibili e risultati sono in `primary-bigint-probes-commands.txt` e `primary-bigint-probes-sha256.txt`. Nessuna misurazione di questo kernel stabilisce una qualifica fisica di durabilità.

### Predicati TEXT su record inline multi-colonna

La shape di lettura TEXT già verificata ammette ora da uno a otto campi
TEXT `NOT NULL` e i restanti BIGINT `NOT NULL`. Il binding prepara gli
ordinali, i limiti dichiarati e le estensioni fisse intermedie. Il lettore
ammette esclusivamente il carrier inline ordinario e controlla ogni tag,
span BIGINT, lunghezza TEXT e il termine esatto del record. Il budget di
decodifica include lo stream e **tutti** i byte delle colonne TEXT,
anche quelle estranee al predicato. La prova vale anche per il layout
logicamente consolidato ancora row-backed con manifest nullo.

Prima di invocare il matcher, il cursore stabilisce le quote originarie
di righe, celle e byte residenti. Il matcher prende in prestito il TEXT
esatto dell'ordinale selezionato solamente durante la sua chiamata.
Confronti binari, LIKE e SIMILAR legati riusano il matcher ordinario,
con gli stessi addebiti del predicato, confronto, preparazione lazy del
pattern e validazione UTF-8 nell'ordine originario. Il range conserva il
proprio addebito dopo la selezione. Un'esclusione ammessa evita le
allocazioni della riga e delle stringhe. Un match materializza la riga
con il decoder tipizzato originario senza addebitarla una seconda volta.
Un errore del predicato raggiunge anch'esso la materializzazione ordinaria
prima di ritornare il diagnostico, affinché un fallimento di allocazione
della riga mantenga la precedenza. Un carrier, una shape o una quota
respinta ricade sul decoder completo della riga prima del matcher.
Un'osservazione dell'ordine primario usa il suo valore effettivo e la
stessa sequenza di righe; il borrow non sopravvive al cursor.

Per R righe raggiunte, C colonne e M match, il controllo dei tag e delle
estensioni richiede O(RC) lavoro oltre ai costi invariati dei predicati
TEXT e dei byte esaminati. La materializzazione costa O(MC) più i byte
selezionati. Una prova respinta aggiunge al più una verifica completa
inline prima della decodifica ordinaria. La shape è limitata a otto
campi TEXT e gli span fissi riusano il controllo nativo dei tag BIGINT.
Non introduce I/O, limiti logici o owner persistiti aggiuntivi. Colonne
nullable, overflow dei valori o dell'intero stream, record malformati e
altre shape conservano il percorso ordinario; raggruppamento e ranking
conservano la visita con ordinali. I byte binari (inclusi zero e UTF-8
non valido) restano distinti dal controllo SQL di validità del pattern.

Gli oracoli mirati dei codec e del cursore coprono entrambi gli ordinali,
lane omesse corrotte, tutti i byte TEXT al confine del budget, payload
ripetuti, borrows su pagine distinte, rifiuto del matcher e precedenza
sulla corruzione. Il cut nativo delle allocazioni verifica il diagnostico
ordinario davanti a un errore concorrente del predicato e il successo
dell'esclusione senza allocare righe. Le fixture SQL confrontano i valori
con l'owner residente, overflow, NULL, bytes binari, UTF-8 malformato,
stop FETCH prima dell'errore successivo, proiezioni ripetute paginabili,
consolidamento, riapertura e predecessore pinned.
[Modello codec](../../../docs/spec/models/v3-row-values.md#invariants-and-refinement) ·
[Modello lettore](../../../docs/spec/models/v3-paged-table-read.md#checked-text-gaps) ·
[Modello SELECT](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md).

### Riuso delle piccole sorgenti JOIN dense

Un cursore nativo fresco, non riavvolto, con owner registrato e schema
interamente BIGINT `NOT NULL`, può trattenere una piccola sequenza completa
nel binding esistente della lane. La soglia è al più 128 RowId possibili
(high water) e 16 colonne. La prima visita rimane quella ordinaria e
cattura esclusivamente le celle controllate e le identità vive effettive
nell'ordine raggiunto. Un fallimento della cattura opzionale o una visita
incompleta non pubblicano il witness. Solo il termine verificato del
cursore abilita la ritenzione dei valori, delle quote originarie di visita
e decodifica, dell'addebito effettivo delle pagine e dell'estensione
residente. Non viene inferito alcun dato da un conteggio del chiamante.

Nelle visite successive, lo stesso owner registrato, il descrittore
esatto, l'owner sano e le quote sufficienti autorizzano il riuso. Il
lettore ristabilisce righe, celle, estensione, ultima identità e stato
terminale con l'addebito fisico originale. Il chiamante trasferisce la
sequenza in prestito al normale stage privato in ordine di incontro.
Il binding resta vivo per l'intera copia. La disponibilità residua del
cursore resta identica per una successiva lookup primaria staged; tutti
i confronti, addebiti SQL, limiti intermedi, match, ordine e primi
errori logici del JOIN restano quelli ordinari. Un owner o un budget non
compatibile lascia il cursor fresco e usa la visita originale. Una
modifica del catalogo, un altro epoch, una sorgente privata o una shape
più ampia richiedono la propria ammissione.

La prima cattura e la copia richiedono O(RC) lavoro per R righe e C
colonne, entro il limite della shape. La memoria di payload del witness
è al più 17 KiB per binding (128×16 interi più 128 RowId), nei quattro
binding della lane esistente. Il riuso elimina le precedenti richieste
di pagina, decodifica sorgente e verifica ripetuta dei locator; conserva
lo stage ordinario e il suo costo di materializzazione. Le fixture del
lettore esercitano entrambi i layout, rifiuto della cattura parziale,
identità e celle esatte, limite byte ridotto, la lookup primaria nello
stato concluso e il cambio epoch con descrittore altrimenti identico.
Il JOIN generale e le sorgenti oltre soglia mantengono le proprie quote;
i tempi end-to-end delle tre relazioni e il picco RSS sono verificati
separatamente dalle sole proprietà del witness.
[Modello JOIN](../../../docs/spec/models/v3-paged-joins.md#native-metadata-and-projected-row-ownership).

### Riuso dei nodi dell'indice primario

La ricerca puntuale e la risoluzione degli estremi di un intervallo TEXT
ordinato condividono la discesa verificata dell'indice primario. Il nuovo
lettore nativo verifica una sola volta l'involucro della pagina e applica
la stessa validazione del contenuto utilizzata dal lettore generico. Una
vista tipizzata conserva il riferimento qualificato della pagina,
l'identità del file, la tabella, la versione dello schema e i vincoli
della colonna chiave. La discesa verifica questa corrispondenza, il livello,
i separatori ereditati dal padre e il risultato della ricerca ordinata.
Un hit continua a risolvere la riga attraverso la directory e a confrontare
la chiave realmente memorizzata. Un miss richiede la normale prova di
assenza. Gli estremi di un intervallo riusano le viste ammesse, mentre il
controllo speculativo conserva i propri limiti, la verifica delle righe
selezionate e il ritorno alla scansione ordinaria in caso di rifiuto.

Ogni corsia può mantenere fino a quattro pagine tipizzate, una per la
radice dell'indice e tre per i nodi recenti. L'allocazione avviene quando
necessaria. La vista prende in prestito i byte immutabili del proprio
owner e la rotazione delle posizioni conserva l'indirizzo dell'allocazione.
La prova è riutilizzabile soltanto con gli stessi oggetti e blocchi di
controllo del binding e dell'epoca registrata, lo stesso descrittore e la
stessa colonna. Il cambio di proprietario invalida le viste, mantenendo
solo la memoria paginata già allocata. L'ammissione addebita ogni richiesta
logica di pagina prima del riuso. Le chiavi esterne richiedono la verifica
ordinaria dei nodi e dei riferimenti di overflow a ogni accesso. Le viste
nuove rimangono provvisorie fino al completamento del controllo puntuale,
della prova di assenza o dell'intervallo. Un rifiuto elimina le prove
provvisorie. Il lettore generico conserva la validazione completa e il
mancato ottenimento di una pagina opzionale di cache ricorre alla normale
pagina di lavoro. I lettori concorrenti conservano owner distinti e
queste prove non introducono ulteriori pin sulle epoche.

Per H nodi attraversati, P byte di pagina e S slot per nodo, il percorso
freddo richiede O(H·P) lavoro di lettura e validazione delle pagine, cui
si aggiungono i confronti delle chiavi e gli eventuali accessi di overflow.
La ricerca richiede O(H log S) confronti. Quando tutti i nodi attraversati
sono già ammessi, si evita la lettura fisica e la ripetizione del controllo
completo degli slot, mantenendo O(H log S) confronti e i controlli dei
separatori con il costo effettivo delle chiavi TEXT. Per chiavi arbitrarie
ordinate restano necessarie queste comparazioni e la verifica della riga
raggiunta. La memoria aggiuntiva delle quattro viste tipizzate è al più
64 KiB di immagini per corsia. Insieme alle sette pagine del precedente
riuso degli involucri per directory e segmenti BIGINT, il massimo è
176 KiB per corsia, cioè 2,75 MiB con sedici corsie. I percorsi frammentati
che eccedono tale capacità mantengono il costo freddo ordinario e il
limite di memoria. Directory, decodifica della riga, overflow e proprietà
del risultato hanno costi e limiti indipendenti.

Le fixture `paged_catalog_reader` alternano nove ricerche su sei foglie,
attraversando il limite di tre nodi recenti, e confrontano valori e
diagnostica dei percorsi nativo, con cache e callback. Verificano
l'ammissione con l'esatto numero di richieste della ricerca ordinaria e
il rifiuto con una richiesta in meno o un limite di byte insufficiente.
Un lettore tipizzato che fornisce un nodo valido ma diverso da quello
richiesto viene respinto. Le verifiche includono chiavi binarie con NUL,
chiavi di overflow, epoche precedenti e successive e owner distinti con
coordinate numeriche coincidenti. Le prove degli intervalli ammettono
soltanto una scansione completa già verificata e rifiutano i budget più
stretti, i prefissi incompleti e le selezioni troppo estese. La fixture
`paged_catalog_reader` è passata nella suite Release integrata di 113
test. Le misurazioni appaiate trattano separatamente latenza dei point hit,
miss, intervalli e RSS.

Resta una seconda verifica durante la preparazione della pubblicazione
delle mutazioni puntuali. Dopo il probe della riga, il writer deve ancora
qualificare i percorsi catalogo, nome e directory nella generazione
attuale e controllare il binding della riga originale. Questo passaggio
serve alla pubblicazione coerente dopo un eventuale rebase. Un ulteriore
riuso richiederebbe una prova che vincoli le stesse coordinate e verifiche
alla generazione effettivamente pubblicata.

[Modello della lettura paginata](../../../docs/spec/models/v3-paged-table-read.md#checked-inline-primary-index-node-reuse).

## Risultati integrati

La campagna nativa `GFS-EVID-NATIVE-V3-COMPACT-REDO-REUSE-20261222`
sul manifesto `7e996cf1d037825ef6c1045fb31673bd5136d343c6686d86b61848047cee7e53`
ha validato 355 osservazioni in 25 profili e ricalcolato indipendentemente
3.386 righe statistiche. Il controllo breve finale ha verificato 40
osservazioni, otto profili e 986 statistiche. Il monitor non ha rilevato
build o compilatori concorrenti durante le misure.

| Indicatore | Delta precedente → candidato | Consolidato precedente → candidato | Riferimento |
| --- | ---: | ---: | ---: |
| Otto lettori, throughput | 321.497 → 451.205 op/s | 273.986 → 363.965 op/s | 369.614 op/s |
| Otto lettori, P99 | 67,666 → 59,125 µs | 102,458 → 86,000 µs | 84,833 µs |
| Otto lettori, picco RSS | 10,453 → 10,891 MiB | 12,484 → 13,047 MiB | 8,203 MiB |
| Misto, writer con checkpoint | 91,26 → 84,02 op/s | 84,31 → 82,76 op/s | 247,88 op/s |
| Misto, read P99 | 591,833 → 471,292 µs | 643,500 → 444,500 µs | 141,958 µs |
| Misto, write P95 | 12,936 → 14,243 ms | 13,085 → 14,841 ms | 4,444 ms |
| Misto, scritture attribuite | 7,625 → 4,625 MiB | 7,625 → 4,625 MiB | 0,441 MiB |
| 1k, singolo UPDATE P99 | 17,307 → 15,329 ms | 15,259 → 16,672 ms | 16,844 ms |
| 1k, singolo INSERT P99 | 15,600 → 15,681 ms | 15,577 → 15,643 ms | 16,952 ms |
| 1k, singolo DELETE P99 | 15,694 → 16,902 ms | 15,807 → 15,912 ms | 17,858 ms |
| 1k CRUD, scritture attribuite | 229,516 → 156,090 MiB | 229,992 → 156,469 MiB | 11,734 MiB |
| TEXT 10k, point hit P50 | 31,250 → 24,771 µs | 31,645 → 24,959 µs | 7,479 µs |
| TEXT 10k, point miss P50 | 12,959 → 1,625 µs | 13,041 → 1,625 µs | 4,604 µs |
| TEXT 10k, range ordinato P50 | 67,584 → 40,979 µs | 66,916 → 41,271 µs | 18,104 µs |
| TEXT 10k, uguaglianza non indicizzata | 2,826 → 0,951 ms | 2,831 → 0,951 ms | 0,502 ms |
| TEXT 10k, LIKE non indicizzata | 3,386 → 1,696 ms | 3,388 → 1,694 ms | 0,968 ms |
| JOIN raggruppato 100k | 24,909 → 25,777 ms | 27,654 → 27,771 ms | 23,783 ms |
| JOIN tre relazioni 100k | 105,792 → 101,583 µs | 195,500 → 123,334 µs | 45,458 µs |
| JOIN tre relazioni 10k | 73,146 → 56,729 µs | 140,146 → 86,355 µs | 20,688 µs |
| Analitica 100k, picco RSS | 28,375 → 37,016 MiB | 37,188 → 37,297 MiB | 26,531 MiB |
| 1M × 30, SQL load | 355.083 → 348.013 righe/s | 357.354 → 348.679 righe/s | 312.363 righe/s |
| 1M × 30, commit e checkpoint | 586,487 → 603,752 ms | 586,723 → 598,985 ms | 114,562 ms |
| 1M × 30, first point lookup | 93,166 → 78,125 µs | 163,625 → 144,375 µs | 90,833 µs |
| 1M × 30, picco RSS | 14,734 → 14,734 MiB | 15,219 → 15,281 MiB | 11,875 MiB |
| TEXT 1 GiB, caricamento | 4,818 → 4,681 s | 8,126 → 8,370 s | 6,789 s |
| TEXT 1 GiB, scansione con reopen e verifica | 0,434 → 0,441 s | 0,402 → 0,418 s | 0,389 s |
| TEXT 1 GiB, picco RSS | 56,328 → 56,203 MiB | 56,641 → 56,188 MiB | 46,438 MiB |

Il throughput read-only a otto client migliora con rapporti mediani
appaiati 1,402× e 1,314×; il delta eroga il 122% del riferimento e il
consolidato il 98,5% tra le mediane dei bracci. Il P99 delta resta
inferiore al riferimento e quello consolidato è vicino alla parità.
Il picco RSS cresce nelle coppie del 4,5% e 4,2% circa. Il profilo misto
usa sette lettori e un writer. Le scritture attribuite scendono del
39,3% nei due layout e migliorano le latenze read P50/P99. Il throughput
writer con checkpoint scende con rapporti appaiati 0,961/0,956 e il
write P95 cresce con rapporti 1,084/1,153; resta un gap importante.
Nel profilo CRUD da 1k le scritture scendono del 32% a circa 156 MiB,
ma restano circa 13,3 volte il riferimento. Tutte le sei mediane P99
delle mutazioni singole restano inferiori al riferimento, mentre le
P50 rimangono superiori. Le mediane del P99 dell'UPDATE consolidato e
DELETE delta crescono rispetto ai bracci precedenti.

Nel profilo TEXT da 10k il point miss è circa 2,83× più rapido del
riferimento, mentre il range è 2,3× più lento. Uguaglianza non indicizzata
migliora quasi 3× e LIKE quasi 2×; conservano gap rispettivamente di
1,9× e 1,75×. Il point hit raggiunge circa 24,8 µs rispetto a 7,479 µs.
Il JOIN a tre relazioni da 10k migliora di fattori appaiati 0,777 e 0,598
sulla durata originale, e quello da 100k di 0,872 e 0,631. Rimangono gap
tra i due layout e il riferimento. Il gruppo JOIN cambia poco. A 100k
l'ordinamento e il rango rimangono favorevoli, mentre il full scan delta
aumenta fra le mediane appaiate pur restando vicino al riferimento.
Il picco RSS analitico delta sale da 28,375 a 37,016 MiB, rapporto
appaiato 1,301 [1,006, 1,305]. I campioni precedenti erano 36,844,
28,375 e 28,375 MiB, quelli candidati 37,047, 37,016 e 36,922 MiB.
La capacità delle memo limitate è molto inferiore alla variazione
osservata; la causa richiede isolamento ulteriore.

Sul milione di righe × 30 colonne l'estensione file (129,797 e 259,734
MiB) e le scritture per byte logico (2,941 e 5,883) rimangono identiche,
coerenti con la normale geometria dei piani grandi. Il SQL load cala
lievemente e resta sopra il riferimento (11,4% e 11,6%); commit e
checkpoint peggiorano con rapporti appaiati 1,029 e 1,021 e restano
circa 5,2 volte il riferimento. La prima ricerca puntuale migliora,
mentre la prima SUM filtrata (82,345 → 85,149 e 73,105 → 76,446 ms;
riferimento 60,392 ms) e il punto ripetuto consolidato hanno mediane
più alte. Il reopen rimane sotto il riferimento.

Nell'unico controllo appaiato da 1 GiB, le estensioni delta 1.287 MiB e
consolidato 1.288,5 MiB rimangono identiche. Il carico delta migliora,
quello consolidato cresce del 3%; le scansioni restano vicine al
riferimento, pur con incrementi del 1,8% e 4,0% dal precedente. CPU ed
energia attribuita dei due layout restano sotto il riferimento; il picco
RSS è pressoché stabile ed eccede quello del riferimento. Le piccole
variazioni su un solo campione richiedono ripetizione.

Il gate protetto richiede macOS build 26B131, mentre il presente host è
26C91. Le osservazioni locali appaiate sono distinte dalla qualificazione
protetta e dalla qualifica fisica del dispositivo.

## Verifiche e rischi residui

Le verifiche integrate Release e ASan/UBSan hanno superato 113 test
ciascuna. Tutti i 35 casi distinti dell'inventario ThreadSanitizer sono
passati in due selezioni (32 e 4 casi con la fixture di formato ripetuta).
I tre casi mirati più lunghi di esecuzione, ranking e group coordinates
sono terminati in 52,50, 40,25 e 46,76 s entro i timeout originari.
Il target di analisi statica ha completato tutti i componenti abilitati,
compresi i kernel e i test di fault, con LLVM 23.1.7. Il formato nativo
pinned 21.1.8 ha verificato 225 sorgenti. I test fault confrontano i byte
indipendenti di entrambi i modi WAL e preservano i tagli, la riparazione e
l'esito dei proprietari registrati. I test del lettore esercitano budget,
corruzioni, cambio di epoch, eviction, chiavi esterne e la precedenza
dell'errore della materializzazione raggiunta.

La modifica della geometria memorizzata del WAL consente il recupero
con questa versione V3. Una versione precedente rifiuta un sidecar
compatto non ritirato; il file principale e il sidecar vuoto mantengono
il formato originale. Le copie di database alternati conservano anche
il sidecar. La nuova cache è bounded per proprietario e per lane, e i
rapporti di memoria e latenza più elevati sono conservati come controlli
di regressione. Il picco analitico delta precedente mostra una
variabilità bimodale. L'aumento osservato nella campagna non stabilisce
un'attribuzione causale alla cache. Le prove sono locali e non sostituiscono
la qualifica fisica su perdita di alimentazione, copertura strutturale,
indipendenza della verifica, DAL e qualificazione degli strumenti.
