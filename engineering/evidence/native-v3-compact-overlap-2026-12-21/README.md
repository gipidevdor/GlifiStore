# Packing fisico, sovrapposizione durevole e letture V3

Evidenza `GFS-EVID-NATIVE-V3-COMPACT-OVERLAP-20261221`.
Campagna nativa Release del 21 dicembre 2026 su Mac16,3, Apple ARM64,
10 processori logici, 16 GiB RAM, macOS 27.3 (26C62), Apple Clang 21.0.0.
La revisione precedente è `30ca77d2ab483967a78c1526266ab0fe849c64bd`.
Il [manifesto candidato](candidate-source-sha256.txt) identifica 199 file
con SHA-256 `e771c3ada4279a97b31f55ea8b410950427aedecebc758875d97dc97cd4a9620`.
La patch finale ricostruisce i cambiamenti nativi e i test a partire da
quella revisione. Il validatore indipendente ha confermato il manifesto,
il piano degli esperimenti, gli otto binari, i comandi e i risultati.

## Rapporto e riproducibilità

La campagna storica conserva i propri dati originali nel commit immutabile
pubblicato `07b0ef413875d81167f2eb060b1f56134d8b42a4`. I due file di risultati, il rapporto e il
manifesto di integrità coincidono byte per byte con quelli della revisione
sorgente locale `c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`, mantenuta dal ramo
`codex/benchmark-archive-v3-compact-overlap-20261221` e usata come base esatta della campagna successiva.
Le copie dei risultati vengono rimosse dal checkout corrente. Il rapporto
conservato, i log di verifica e le impronte rimangono nel checkout. Il
[registro delle campagne](../../benchmark-retention.json) identifica le due
campagne accettate più recenti. Il [manifesto originale](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/SHA256SUMS)
riporta le impronte dei file prima della rimozione.

I comandi seguenti recuperano i dati originali in una directory temporanea.

```sh
archive_dir=$(mktemp -d "${TMPDIR:-/tmp}/glifistore-compact-overlap.XXXXXX")
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-raw.jsonl.gz > "$archive_dir/paired-raw.jsonl.gz"
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-summary.csv > "$archive_dir/paired-summary.csv"
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-compact-overlap-2026-12-21/SHA256SUMS > "$archive_dir/SHA256SUMS"
```

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/results.md), [statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/paired-raw.jsonl.gz) e [validazione offline](validator.log).
- [Ambiente e identità sorgenti e binarie](environment.json),
  [comandi](commands.jsonl), [esito](outcome.json),
  [manifesto precedente](prior-source-sha256.txt) e
  [manifesto candidato](candidate-source-sha256.txt).
- [Ricostruzione dei sorgenti e dei test](candidate-source.patch.gz),
  [riproduzione](commands.txt), [impronte degli strumenti](tooling-sha256.txt),
  comandi di compilazione [precedenti](prior-compile-commands.json.gz) e
  [candidati](candidate-compile-commands.json.gz).
- [Ammissione al gate protetto](protected-admission.log),
  [formato](format.log) e [assurance](assurance.log).
- [Build Release](release-build.log.gz), [test Release](release-tests.log),
  [selezione iniziale delle fixture](initial-focused-release-tests.log),
  [fixture finali](final-fixtures.log) e [controllo breve finale](final-smoke-validator.log).
- [Build ASan/UBSan](asan-build.log.gz), [test ASan/UBSan](asan-tests.log),
  [analisi statica](analyze-build.log.gz), [build ThreadSanitizer](tsan-build.log.gz),
  [inventario race](tsan-inventory.log), [test race principali](tsan-main-tests.log)
  e [fixture race più estese](tsan-heavy-tests.log).
- [Policy documentale](documentation.log), [workflow](workflows.log),
  [build Doxygen](doxygen-build.log), [pubblicazione Doxygen](doxygen-publication.log),
  [retention](retention-publish.log), [pulizia](cleanup.log) e
  [verifica degli strumenti](tooling-verification.log).

Il protocollo appaiato alterna i bracci del prodotto prima e dopo
l'intervento, in delta e consolidato, e del riferimento SQL esterno sullo
stesso host. Input, oracoli, impostazioni di durabilità e confini di misura
coincidono per ogni confronto ammesso. Le statistiche riportano la mediana
dei singoli bracci e i rapporti appaiati con il minimo e massimo osservati.
Latenze individuali, throughput simultaneo, CPU, RSS e traffico I/O
conservano i rispettivi confini di misura. La matrice contiene 355 osservazioni
accettate su 25 profili completi, con 3.386 righe statistiche ricalcolate
offline. Il controllo breve finale contiene 40 osservazioni su otto profili
con 986 righe statistiche ricalcolate. Quest'ultimo funge da oracolo di
verifica, conservato nel log del validatore.

## Decisioni algoritmiche

### Autorità del writer e sovrapposizione I/O

Il writer acquisisce la propria mutex esclusiva prima del gate condiviso
del file. Conserva l'autorità di preparazione, trasporto e pubblicazione
anche quando rilascia il gate dopo l'ammissione completa delle immagini
con destinazioni estranee a tutti gli owner leggibili. L'ammissione
copre la coda nuova e l'esatta eccezione verificata di riuso del RootSet
predecessore, con relativo controllo dell'envelope e claim immutabile
temporaneo. Le altre forme di riuso e reclamation percorrono il gate
esclusivo ordinario. Le SELECT nelle corsie esistenti leggono root
immutabili mentre il writer trasferisce e sincronizza WAL e immagini del
main file. Il writer riacquisisce il gate prima di pubblicare la generazione
o il poison terminale. Le letture già completate sull'owner precedente
conservano risultati validi.

Con F immagini committate di B byte, lavoro e trasferimento rimangono
O(FB), con gli stessi confini di sincronizzazione. L'ammissione riusa le
classificazioni delle immagini già calcolate, e l'eccezione RootSet costa
al più una lettura e un controllo di pagina di dimensione fissa. Una mutex
e un rilascio/riacquisizione del gate per commit qualificato aggiungono
stato costante. La riduzione possibile riguarda l'attesa dietro il
trasporto. I tempi di preparazione, lock, I/O e pubblicazione richiedono
misure separate.
[ADR 0066](../../../docs/adr/0066-v3-durable-read-overlap.md) ·
[Modello operativo](../../../docs/spec/models/v3-durable-read-overlap.md).

### Record BIGINT compatti

Il carrier GRC3 ammette il modo 2 per almeno tre colonne BIGINT NOT NULL
entro lo stesso limite inline, con tutti i valori rappresentabili come
int32 con segno. Il record conserva il prefisso di otto byte seguito da
4C byte little-endian, contro 9C della rappresentazione tagged per C
colonne. Il tentativo di codifica resta privato e il primo valore fuori
dominio produce il record tagged ordinario. L'encoder ARM64 controlla
che il restringimento sia reversibile, il decoder allarga gruppi di
quattro lane, e i tail scalari conservano la stessa rappresentazione.
Le forme precedenti GRC3 rimangono leggibili nella loro geometria. Le quote
logiche SQL e del catalogo restano nove byte per BIGINT in tutti i carrier.
Il confronto del witness di mutazione fra forme tagged e compatta
verifica l'uguaglianza dei valori con la stessa identità e versione.

Il costo per record è O(C), compreso il tentativo rifiutato e il fallback,
con scratch privato limitato alla larghezza inline. Per R righe compatte
uniformi, B byte di payload pagina e H byte di prefisso row-page, la
geometria ammette `ceil(R / floor((B-H)/(28+4C)))` pagine di record. Il
packer verifica ogni estensione reale. Righe miste mantengono il limite
fisico ordinario. Indici, directory, byte logici, checksum, WAL e
acknowledgment conservano i rispettivi controlli. La quantità di byte
registrati e scritti dipende dai valori effettivi.
[ADR 0067](../../../docs/adr/0067-v3-compact-bigint-rows.md) ·
[Modello](../../../docs/spec/models/v3-compact-bigint-rows.md).

### Segmenti colonnari e carrier di gruppi adiacenti

Il segmento con R righe conserva `T = ceil(R/256)` tile e
`G = ceil(T/7)` gruppi logici. Il modo 1 del manifest raggruppa al massimo
tre witness tile contigui per pagina entro lo stesso gruppo di sette.
Ogni witness mantiene RowId, versione, owner, ordine e ordinata iniziale.
L'ammissione conserva al massimo 768 witness (12 KiB) e un solo locator
richiede al più una pagina witness. Il modo 2 ammette la stessa geometria
per segmenti di almeno quattro gruppi, otto–32 colonne tutte BIGINT NOT NULL.
I carrier GCS3 raccolgono payload GCP3 adiacenti nello stesso gruppo e
radix leaf. Gli slot logici restano distinti e ogni slot del carrier
deve indicare l'esatta pagina con la sua generazione. Il decoder separa
envelope fisico e geometria condivisa dalla verifica del gruppo e tile
logici raggiunti. La granulosità del controllo condiviso è quella della
nuova pagina fisica e ogni blocco logico mantiene il proprio punto di
ammissione.

L'ammissione delle pagine usa il precedente limite superiore `G × C`
per C colonne e il conteggio esatto dei witness e dei livelli della
directory. Il writer procede in ordine delle colonne con packing next-fit
massimale per prefissi di payload adiacenti. La preparazione parallela
riusa i risultati per colonna già completati. La scalare mantiene al più
un payload lookahead oltre al carrier. Ogni colonna codificata è esaminata
al più due volte e copiata nel carrier, con costo lineare nei byte
codificati e spazio aggiuntivo limitato a due payload di dimensione pagina
oltre allo scratch già ammesso per i worker. Il lookahead conserva il suo
esito e una precedente append fisica fallita mantiene precedenza.
I carrier fisici sono al più `G × C` e il numero effettivo dipende dalla
compressione. La directory mantiene il costo logaritmico e il lettore
condivide le pagine verificate solo fra coordinate appartenenti allo
stesso owner. La proiezione unaria trattiene al più un carrier,
mentre la lettura completa può ammortizzare le pagine fra colonne.
Il verificatore visita tutti gli slot logici, inclusi i valori coperti
da override. I modi precedenti mantengono le proprie geometrie.
[ADR 0068](../../../docs/adr/0068-v3-packed-column-witnesses.md) ·
[ADR 0069](../../../docs/adr/0069-v3-packed-column-group-pages.md) ·
[Modello](../../../docs/spec/models/v3-durable-column-segments.md).

### Directory di localizzazione

I nuovi leaf GVD3 usano il modo 1 da 33 byte per entry rispetto ai 48
originari. Conservano RowId e versione completi, i 64 bit di birth e
l'esatta coordinata record `(page_id << 10) | slot`, oppure i due campi
segmento/ordinale completi. Il dominio ammesso di page ID e slot rende
la composizione iniettiva. Branch e leaf modo 0 restano leggibili.
La capacità di leaf passa da 339 a 494 entry. Il builder ascendente
richiede `ceil(R/494)` leaf per R righe nella nuova forma, più livelli
branch arrotondati, con una sola leaf temporanea. La verifica di N entry
richiede O(N) controlli e stato preso in prestito costante. Accesso
all'entry O(1), ricerca O(log N) in leaf, una pagina per nodo raggiunto.
Una modifica copia al più N entry e O(H) pagine di percorso per altezza
H. I fence, range, owner, root e WAL restano soggetti ai controlli V3.
[ADR 0070](../../../docs/adr/0070-v3-compact-row-directory.md) ·
[Modello](../../../docs/spec/models/v3-compact-row-directory.md).

### Prima ricerca puntuale e chiavi variabili

Le due hit puntuali esatte già disponibili per binding permettono di
ammettere il memo di pagine dopo chiavi distinte. L'owner opzionale
della corsia nasce dopo la prima coppia distinta e una chiave trattenuta
con quota più stretta ricade sulla traversata ordinaria. Il memo può
riusare solo immagini già controllate, per binding e weak epoch owner
esatti, conservando riferimenti, ruolo, quote di lettura e verifiche
downstream. Il numero di slot resta al più otto immagini da 16 KiB per
corsia, con osservazione e selezione limitate e una copia di pagina dopo
ogni nuova ammissione. Le immagini provisional diventano riusabili solo
al completamento della ricerca. I costi freddi e ripetuti sono misurati
separatamente dalle sequenze a chiavi variabili.
[Modello](../../../docs/spec/models/v3-paged-table-read.md#bounded-native-point-page-memo).

### JOIN e fold terminale

La ricerca per uguaglianza signed con input destro R ≤ 64, almeno 64
righe a sinistra e almeno 16 probe per riga destra conserva R chiavi
verificate tipizzate e la permutazione ordinaria. Sedici slot memoizzano
l'intervallo di match per chiave precisa e il costo effettivo del lower
bound. Ogni match conserva il punto di comparazione e di ammissione,
compreso il costo dell'eventuale disuguaglianza finale. Con L probe sinistri,
M match, il costo del sort è O(R log(R+1)). Un hit ha costo O(1) prima
dell'emissione dei match. Il worst case rimane O(L log(R+1)+M) anche con
collisioni o chiavi tutte distinte, con scratch aggiuntivo costante.

Una GROUP BY sul lato destro di INNER JOIN a una sola uguaglianza
BIGINT nonnullable fra sorgenti committed, con R ≤ 16, può trattenere
durante la normale emissione la prova di somma sequenziale di un'unica
lane sinistra. Sono ammessi la chiave diretta, COUNT(*) e SUM di quella
lane, con ordinamento finale già vincolato alle proiezioni. Ogni match
aggiorna il bucket corrispondente solo dopo il normale controllo di
capienza, addebito e append di coppia, usando esclusivamente la riga
già verificata dal matcher. Conserva count, prima coppia del gruppo e
subtotal o posizione del primo overflow. L'aritmetica latente resta
privata fino al completamento del JOIN. La normale GROUP BY conserva
da quel momento la raccolta dei rappresentanti e cardinalità, la
comparazione e il suo addebito, senza O(M) link dei membri. Alla domanda
SUM, restituisce il risultato provato o l'esatto primo overflow con
addebito di due unità per membro fino al prefisso raggiunto. La quota
insufficiente mantiene precedenza all'overflow. Il costo di preparazione
è O(R²) su un dominio limitato, di aggiornamento O(M), e il retained
proof O(R). Restano O(M) coordinate di coppia e il normale costo di
raggruppamento. Ogni SUM provata elimina la rilettura dei membri. La
prova rifiutata ricade nella raccolta ordinaria senza ripetere il JOIN.
[Matcher](../../../docs/spec/models/relational-joins.md#repeated-signed-match-runs) ·
[Prove di SUM](../../../docs/spec/models/v3-paged-joins.md#terminal-sum-proof-over-a-completed-pair-stage).

### Materializzazione e ordinamento

La proiezione diretta di tutte le colonne in ordine, senza predicati,
correlazioni o aggregati, può trasferire la riga già controllata dal
cursore al normale owner del risultato. Per il caso nonnullable BIGINT
entro la lunghezza inline e con high water di almeno 64 righe, usa
invece una span tipizzata di scratch. Il decoder verifica ogni record e
locator, compresi carrier e segmenti ammessi. La forma fissa da nove
byte per cella resta sotto il limite di 64 MiB all'intera quota di
un milione di celle. Dopo offset e ammissione row/cell l'addebito per
riga equivale agli addebiti per colonna. Il collector blocking compatto
riceve direttamente i signed lane, mentre quello ordinario costruisce
una sola Row al momento dell'append. L'ordinamento mantiene la medesima
comparazione e il relativo addebito. Con N righe visitate di C colonne,
la decodifica e ammissione sono O(NC), con scratch O(C) sempre limitato
dalla larghezza inline. Lo spazio, lo spool e la consegna paginata
conservano i limiti originari. Il costo di ordinamento è separato.
[Modello](../../../docs/spec/models/v3-paged-statement-results.md#owning-cursor-identity-projection).

## Risultati principali

Le tabelle sintetiche riportano le mediane indipendenti prima e dopo e
la mediana del riferimento. Il CSV completo contiene i rapporti appaiati
(candidate/prior), l'intervallo osservato e ogni metrica aggiuntiva.
Valori di dimensione e RSS sono in MiB binari.

### Scala durevole e residenza

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| 1.000 × 3, file, MiB | 0,344 → 0,328 | 0,641 → 0,594 | 0,020 |
| 1.000 × 3, picco RSS, MiB | 8,422 → 8,391 | 8,938 → 8,938 | 6,906 |
| 1.000 × 3, commit e checkpoint, ms | 16,528 → 16,323 | 14,541 → 16,169 | 7,618 |
| 1.000 × 3, caricamento completo, righe/s | 57.801 → 58.616 | 29.139 → 28.469 | 123.019 |
| 10.000 × 3, file, MiB | 1,406 → 1,125 | 3,094 → 2,312 | 0,121 |
| 10.000 × 3, picco RSS, MiB | 10,156 → 9,750 | 12,281 → 10,719 | 7,391 |
| 10.000 × 3, commit e checkpoint, ms | 20,405 → 19,553 | 19,948 → 19,465 | 9,206 |
| 10.000 × 3, caricamento completo, righe/s | 429.480 → 447.737 | 203.143 → 211.531 | 714.569 |
| 10.000 × 30, file, MiB | 3,781 → 2,156 | 8,000 → 3,594 | 0,895 |
| 10.000 × 30, picco RSS, MiB | 17,906 → 12,766 | 18,984 → 14,688 | 8,812 |
| 10.000 × 30, commit e checkpoint, ms | 25,444 → 22,807 | 25,131 → 23,054 | 11,434 |
| 10.000 × 30, caricamento completo, righe/s | 179.290 → 185.946 | 108.839 → 119.184 | 243.379 |
| 100.000 × 30, file, MiB | 35,672 → 19,516 | 74,719 → 32,609 | 8,969 |
| 100.000 × 30, picco RSS, MiB | 14,516 → 14,500 | 15,328 → 15,297 | 11,719 |
| 100.000 × 30, commit e checkpoint, ms | 112,338 → 87,826 | 110,904 → 87,469 | 30,050 |
| 100.000 × 30, caricamento completo, righe/s | 246.760 → 263.345 | 162.960 → 183.142 | 285.405 |
| 1.000.000 × 30, file, MiB | 354,984 → 193,188 | 743,922 → 323,125 | 89,723 |
| 1.000.000 × 30, picco RSS, MiB | 14,656 → 14,625 | 15,438 → 15,344 | 11,938 |
| 1.000.000 × 30, commit e checkpoint, ms | 902,535 → 665,607 | 913,105 → 670,399 | 108,295 |
| 1.000.000 × 30, caricamento completo, righe/s | 258.872 → 284.399 | 175.996 → 202.033 | 299.717 |

A un milione di righe × 30 colonne l'estensione logica del main file
diminuisce del 45,6% e 56,6%, ovvero di 161,797 e 420,797 MiB per i
due layout. Le scritture attribuite diminuiscono del 35,9% e 45,1%.
Il commit e checkpoint diminuiscono del 26,3% e 26,6% tra le mediane.
I rapporti appaiati sono 0,766 [0,710–0,778] e 0,734 [0,689–0,754].
Il consolidamento passa da 1.873,634 a 1.434,948 ms. Il caricamento
SQL arriva a circa 350 mila righe/s, sopra le circa 310 mila del
riferimento. Includendo tutte le fasi, il delta raggiunge 284 mila
righe/s contro 300 mila e il consolidato 202 mila. La riduzione delle
pagine mantiene stabile la residenza al milione e abbassa l'RSS agli
scaglioni intermedi. Al controllo di 1.000 righe il consolidato presenta
un aumento del commit/checkpoint da 14,541 a 16,169 ms e un lieve calo
del caricamento completo. Le latenze dei commit nativi restano più alte
del riferimento e raggiungono 6,15–6,19 volte al milione. L'estensione
finale resta 2,15–3,60 volte maggiore.

### Letture puntuali, aggregate e window a un milione × 30 colonne

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Caricamento SQL, righe/s | 341.868 → 350.244 | 346.162 → 349.031 | 309.809 |
| Caricamento durevole prima del consolidamento, righe/s | 258.872 → 284.399 | 262.382 → 282.620 | 299.717 |
| Scritture attribuite, MiB | 1.348,941 → 864,113 | 2.799,730 → 1.537,527 | 201,715 |
| Byte scritti per byte logico | 5,894 → 3,775 | 12,232 → 6,718 | 0,881 |
| COUNT ripetuto P50, µs | 1,209 → 1,375 | 1,334 → 1,458 | 23.561,000 |
| Prima ricerca puntuale, µs | 102,083 → 95,709 | 311,959 → 159,208 | 76,750 |
| Ricerca puntuale ripetuta P50, µs | 2,250 → 2,458 | 2,542 → 3,208 | 21,375 |
| Prima SUM filtrata, ms | 161,705 → 100,030 | 102,912 → 79,804 | 59,516 |
| SUM filtrata ripetuta P50, µs | 1,916 → 1,708 | 1,792 → 1,834 | 59.571,458 |
| Prima finestra ordinata, µs | 198,750 → 196,917 | 649,333 → 392,625 | 169,167 |
| Finestra ordinata ripetuta P50, µs | 33,625 → 33,333 | 33,625 → 32,542 | 135,709 |
| Riapertura, ms | 5,374 → 6,000 | 4,911 → 5,144 | 0,968 |
| Rollback, µs | 69,916 → 69,417 | 74,875 → 69,208 | 23,542 |

Il primo SUM filtrato scende del 38,1% e 22,5% tra le mediane. Il primo
point consolidato scende del 49,0% e la prima finestra consolidata del
39,5%. Il point ripetuto e COUNT ripetuto conservano il vantaggio rispetto
al riferimento e presentano al milione mediane più alte di quelle
precedenti. La mediana dei rapporti appaiati del point ripetuto è 1,113
[0,800–1,222] in delta e 1,033 [0,843–1,426] in consolidato. Per COUNT
ripetuto è 1,206 [1,033–1,222] e 1,094 [1,093–1,306]. La riapertura
sale da 5,374 a 6,000 ms e da 4,911 a 5,144 ms, contro 0,968 ms,
con rapporti appaiati dispersi rispettivamente 0,556–1,580 e 0,924–1,622.
Sono controlli espliciti da ripetere nelle prossime iterazioni.

### Concorrenza

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| 1 client, letture/s | 63.834 → 73.110 | 48.537 → 53.691 | 249.807 |
| 1 client, P99 completamento, µs | 32,542 → 31,833 | 54,458 → 51,209 | 6,833 |
| 1 client, picco RSS, MiB | 9,641 → 9,188 | 11,688 → 10,281 | 6,859 |
| 2 client, letture/s | 119.564 → 133.881 | 92.985 → 104.087 | 332.441 |
| 2 client, P99 completamento, µs | 33,834 → 36,375 | 52,208 → 50,417 | 17,042 |
| 2 client, picco RSS, MiB | 9,797 → 9,359 | 11,906 → 10,531 | 7,047 |
| 4 client, letture/s | 225.828 → 250.561 | 179.917 → 194.417 | 422.188 |
| 4 client, P99 completamento, µs | 37,750 → 40,125 | 54,875 → 75,958 | 28,417 |
| 4 client, picco RSS, MiB | 10,062 → 9,688 | 12,531 → 11,172 | 7,391 |
| 8 client, letture/s | 295.213 → 304.907 | 255.992 → 275.203 | 361.909 |
| 8 client, P99 completamento, µs | 70,542 → 74,959 | 78,750 → 96,959 | 82,833 |
| 8 client, picco RSS, MiB | 10,781 → 10,438 | 13,797 → 12,391 | 8,188 |
| Mixed 10.000 righe, 8 client, letture/s | 434,40 → 426,30 | 416,40 → 430,44 | 1.796,69 |
| Mixed 10.000 righe, 8 client, writer con checkpoint, op/s | 62,06 → 60,90 | 59,49 → 61,49 | 248,31 |
| Mixed 10.000 righe, 8 client, letture P99, µs | 91.750,417 → 393,333 | 67.618,375 → 634,667 | 134,083 |
| Mixed 10.000 righe, 8 client, picco RSS, MiB | 11,234 → 10,484 | 13,906 → 12,297 | 7,750 |
| Mixed 1.000 righe, 2 client, letture/s | 59,45 → 60,03 | 59,50 → 59,69 | 267,64 |
| Mixed 1.000 righe, 2 client, writer con checkpoint, op/s | 59,45 → 60,03 | 59,50 → 59,69 | 265,25 |
| Mixed 1.000 righe, 2 client, letture P99, µs | 353.106,375 → 51,500 | 417.943,958 → 88,500 | 14,083 |
| Mixed 1.000 righe, 2 client, scritture P99, ms | 20,992 → 17,061 | 19,003 → 19,107 | 4,995 |
| Mixed 1.000 righe, 2 client, picco RSS, MiB | 8,594 → 8,453 | 9,062 → 8,984 | 6,875 |

A otto lettori il throughput raggiunge circa l'84% e il 76% del
riferimento. Il P99 di sola lettura aumenta a quattro e otto client,
in particolare in consolidato (75,958 e 96,959 µs contro 28,417 e
82,833 µs del riferimento). Il picco RSS e l'energia attribuita
calano per entrambi i layout a ogni numero di client misurato.
Nel carico misto da 10.000 righe e otto client il P99 delle letture
scende di 233,3 e 106,5 volte tra le mediane. I rapporti appaiati delle
latenze sono 0,00429 [0,00339–0,00951] e 0,00939 [0,00554–0,00977].
Il writer resta circa 61 operazioni/s rispetto alle 248 del riferimento.
Le letture di questo carico hanno ancora P99 pari a 2,93–4,73 volte il
riferimento.

Ogni ack nativo comprende WAL, installazione main file e ritiro durevole.
Il riferimento effettua il checkpoint a fine carico, incluso nel
throughput del writer. Le latenze individuali mantengono il proprio
confine di acknowledgment. Il tasso di completamento del writer,
il P99 delle letture e il throughput simultaneo restano metriche distinte.

### Analitico

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| 1.000 righe, scansione completa, ms | 0,170 → 0,105 | 0,191 → 0,141 | 0,110 |
| 1.000 righe, ordinamento, ms | 0,261 → 0,197 | 0,288 → 0,241 | 0,216 |
| 1.000 righe, JOIN raggruppato, ms | 0,363 → 0,202 | 0,415 → 0,255 | 0,187 |
| 1.000 righe, JOIN a tre relazioni, µs | 69,730 → 66,375 | 138,354 → 134,500 | 18,605 |
| 1.000 righe, ROW_NUMBER 128 righe, µs | 81,646 → 76,500 | 109,063 → 103,083 | 90,521 |
| 1.000 righe, picco RSS, MiB | 9,250 → 9,234 | 9,969 → 9,844 | 7,203 |
| 10.000 righe, scansione completa, ms | 1,663 → 0,965 | 1,769 → 1,186 | 1,094 |
| 10.000 righe, ordinamento, ms | 3,356 → 2,702 | 3,481 → 2,933 | 2,424 |
| 10.000 righe, JOIN raggruppato, ms | 6,225 → 3,460 | 6,493 → 3,634 | 1,830 |
| 10.000 righe, JOIN a tre relazioni, µs | 81,730 → 77,583 | 155,062 → 150,792 | 21,000 |
| 10.000 righe, ROW_NUMBER 128 righe, µs | 89,145 → 82,188 | 117,604 → 111,021 | 95,396 |
| 10.000 righe, picco RSS, MiB | 11,984 → 11,219 | 14,156 → 13,172 | 9,281 |
| 100.000 righe, scansione completa, ms | 17,948 → 10,614 | 19,553 → 13,197 | 10,969 |
| 100.000 righe, ordinamento, ms | 34,618 → 23,437 | 35,279 → 25,452 | 33,856 |
| 100.000 righe, JOIN raggruppato, ms | 62,401 → 28,266 | 64,490 → 30,355 | 23,701 |
| 100.000 righe, JOIN a tre relazioni, µs | 123,416 → 114,042 | 214,333 → 202,250 | 45,583 |
| 100.000 righe, ROW_NUMBER 128 righe, µs | 101,625 → 90,042 | 133,583 → 124,292 | 129,167 |
| 100.000 righe, picco RSS, MiB | 36,781 → 36,844 | 37,125 → 37,234 | 26,516 |

A 100.000 righe la scansione delta raggiunge 10,614 ms contro 10,969 ms
del riferimento, mentre quella consolidata raggiunge 13,197 ms. I due
ordinamenti completi raggiungono 23,437 e 25,452 ms contro 33,856 ms.
I JOIN raggruppati scendono del 54,7% e 52,9% tra le mediane, con
rapporti appaiati 0,453 [0,449–0,474] e 0,469 [0,468–0,472]. Lo scarto
residuo sul riferimento è pari a circa 1,19 e 1,28 volte a 100.000 righe,
e 1,89 e 1,99 volte a 10.000 righe. Le JOIN a tre relazioni mantengono
uno scarto di circa 2,50 e 4,44 volte a 100.000 righe. ROW_NUMBER su
128 righe supera ora il riferimento in entrambi i layout a tale scala.
Il processo analitico mantiene il picco di circa 37 MiB rispetto ai
26,516 MiB del riferimento, con spread appaiato fino a circa 1,30.

### Controlli di mutazione, recupero e TEXT

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| UPDATE singolo durevole P99, ms | 19,181 → 18,523 | 17,489 → 18,537 | 14,906 |
| INSERT singolo durevole P99, ms | 19,468 → 18,585 | 18,575 → 18,820 | 15,973 |
| DELETE singolo durevole P99, ms | 19,673 → 19,752 | 18,117 → 19,821 | 15,971 |
| Recupero parent 10.000 righe, ms | 6,823 → 6,326 | 6,863 → 6,527 | 10,615 |
| Riapertura del recovery, ms | 4,416 → 4,621 | 4,340 → 4,612 | 0,571 |
| Range TEXT 10.000 righe P50, ms | 3,094 → 3,138 | 3,093 → 3,068 | 0,018 |
| Point TEXT hit 10.000 righe P50, ms | 0,035 → 0,032 | 0,036 → 0,032 | 0,007 |
| Uguaglianza TEXT 10.000 righe P50, ms | 2,988 → 2,988 | 2,984 → 2,969 | 0,509 |
| Caricamento TEXT 1 GiB, s | 4,991 → 5,220 | 15,632 → 15,689 | 6,724 |
| Scansione TEXT 1 GiB, s | 1,280 → 1,633 | 1,868 → 1,834 | 0,407 |
| Riaperture TEXT 1 GiB, s | 0,164 → 0,530 | 0,477 → 0,516 | 0,015 |
| CPU TEXT 1 GiB, s | 4,498 → 4,480 | 8,099 → 8,019 | 5,776 |
| Energia attribuita TEXT 1 GiB, J | 3,418 → 3,419 | 6,141 → 6,106 | 7,152 |
| File TEXT 1 GiB, MiB | 1.287,000 → 1.287,000 | 2.570,000 → 2.570,000 | 1.028,250 |
| Picco RSS TEXT 1 GiB, MiB | 54,234 → 54,250 | 54,297 → 54,281 | 45,625 |
| Scansione TEXT 32 MiB, ms | 42,504 → 42,504 | 40,577 → 42,317 | 16,618 |

Le mutazioni singole consolidate mostrano mediane P99 crescenti per le
tre operazioni. DELETE e UPDATE aumentano da 18,117 e 17,489 a 19,821 e
18,537 ms. Il rapporto appaiato di DELETE è 1,104 [1,001–1,110], di
UPDATE 1,057 [0,959–1,105] e di INSERT 1,121 [0,853–1,336]. Il recupero
del processo a 10.000 righe richiede 6,326–6,527 ms di parent wall time
contro 10,615 ms. La sola fase di riapertura impiega 4,621 e
4,612 ms contro 0,571 ms. Il range TEXT a 10.000 righe rimane un
divario importante.

La campagna TEXT usa 1 GiB logico, 8.192 valori in 32 partizioni
indipendenti da 32 MiB, un'osservazione per braccio e un controllo
separato da 32 MiB. La precedente campagna con 17 GiB resta l'evidenza
storica oltre la RAM del Mac. Nell'osservazione da 1 GiB il tempo totale
delta sale del 9,3% e la scansione con riapertura sale del 27,5%, con
la riapertura da 164 a 530 ms e il nucleo `scan_ns` da 1,028 a 1,011 s.
Nel consolidato la scansione completa scende dell'1,8% e il tempo
totale è pressoché stabile. I contatori di CPU ed energia delta restano
vicini alla coppia precedente e il picco RSS è circa 54 MiB. Le latenze
TEXT, soprattutto la riapertura, necessitano più coppie per valutare la
variabilità del risultato. La cache del filesystem è gestita dal
sistema operativo. CPU, energia e traffico I/O sono attribuiti al
processo. Il profilo verifica partizioni indipendenti alla scala
effettivamente misurata.

## Verifiche integrate e priorità residue

Il profilo Release finale ha superato 113 test. Le prime fixture di
append sparso e lettura dense construction sono state adattate alla
nuova capacità di 494 entry per leaf, per conservare i casi oltre il
confine di leaf e le verifiche di ammissione fino a un quarto della
sorgente. La prima selezione mirata aveva rilevato due fallimenti di
queste fixture. Il controllo finale delle due fixture e del formato è
passato e il controllo breve ha confermato 40 osservazioni con 986
righe statistiche ricalcolate. Il gate prestazionale protetto esige
macOS 26B131, mentre il Mac misurato usa 26C62. Il suo stato di
ammissione è inconcludente.

ASan/UBSan ha superato tutti i 113 test, senza segnalazioni. Le due
selezioni ThreadSanitizer coprono tutte le 35 voci dell'inventario: 32 nella
prima e tre casi aggiuntivi nella seconda, oltre alla fixture di formato
ripetuta. Tutte sono passate nei timeout originali. I casi completi
`paged_execution`, `paged_ranking_coordinates` e `paged_group_coordinates`
hanno impiegato rispettivamente 55,07,
44,48 e 47,02 s.
Il caso `durable_read_overlap` copre le finestre concorrenti e gli esiti
di fault deterministici in 0,77 s. L'analisi statica nativa
ha superato tutti i target abilitati, con LLVM 23.1.7. Nessun cambiamento
dei sorgenti produttivi o delle fixture è stato necessario dopo la
campagna misurata. I log finali di controllo, pubblicazione locale Doxygen,
assurance, integrità e pulizia sono collegati all'inizio del rapporto.

La compatibilità richiede l'accettazione nei decoder attuali dei carrier
V3 precedenti secondo i rispettivi modi. Un reader precedente può
rigettare i nuovi modi quando li raggiunge. I carrier alternativi
conservano gli addebiti logici e le normali transizioni di WAL, anchor,
recovery e rollback. L'overlap amplia la sola ammissione dei lettori
sulle destinazioni ammesse e conserva i limiti di corsie e snapshot.
La perdita fisica di alimentazione, wall time limitato, fairness dello
scheduler e conformance SQL:2023 completa richiedono qualificazioni
separate.

Le priorità residue riguardano il costo dei commit e la pressione sui
byte durevoli, con possibili ulteriori refinements dell'anchor, del
checkpoint e del riuso sicuro delle destinazioni. La riapertura, i
lookup freddi, il range TEXT e i payload misti richiedono un'ammissione
fisica più economica con le medesime verifiche. La GROUP BY e le JOIN
con input destro più esteso, chiavi generiche e più relazioni richiedono
strategie proporzionate all'output e ai prefissi effettivamente ammessi.
Le letture a più client, le code di latenza e le regressioni warm e CRUD
restano controlli obbligatori. Ogni intervento successivo deve mantenere
gli owner, i limiti e il primo errore secondo i modelli componenti, con
un nuovo controllo appaiato a parità di workload.
