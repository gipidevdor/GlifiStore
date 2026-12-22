# Record BIGINT stretti, letture TEXT e trasporto durevole V3

Evidenza `GFS-EVID-NATIVE-V3-NARROW-TEXT-DURABILITY-20261222`.
La campagna nativa del 22 dicembre 2026 parte dallo snapshot esatto
`c10331cd26c2d4dcdd9d8b63ac368c1a7a302d6f`, conservato dal ramo
locale `codex/benchmark-archive-v3-compact-overlap-20261221`. Il
[manifesto della precedente campagna](../native-v3-compact-overlap-2026-12-21/candidate-source-sha256.txt)
identifica il sorgente produttivo di tale snapshot. I due worktree nativi
detached per il confronto finale sono stati creati sotto
`/private/var/tmp`, separatamente dal checkout Documents sincronizzato.
La revisione e la patch esatta consentono di ricostruire il confronto
seguendo [i comandi](commands.txt).
Apple M4 arm64, Mac16,3, 10 processori logici, 16 GiB RAM, macOS 27.3
(26C62), APFS e Apple Clang 21.0.0. Il [manifesto candidato](candidate-source-sha256.txt)
identifica 199 file con SHA-256
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.
La matrice integrata ha accettato tutte le 355 osservazioni indipendenti
in 25 profili. Il validatore ha ricalcolato 3.386 righe statistiche e
confermato le identità sorgente, binarie e del piano di misura. Il
controllo breve finale ha verificato 40 osservazioni in otto profili
con 986 statistiche ricalcolate. Il controllo isolato della codifica BIGINT stretta
ha verificato 75 osservazioni, cinque profili e 840 righe statistiche
ricalcolate. È un controllo preliminare con validazione conservata a
parte. La matrice grezza originale riguarda il candidato integrato ed è conservata nell'archivio immutabile.

## Rapporto e riproducibilità

La campagna storica conserva i propri dati originali nel commit pubblico
immutabile `07b0ef413875d81167f2eb060b1f56134d8b42a4`. Le copie dei due file di risultati, il rapporto
e il manifesto di integrità coincidono byte per byte con quelli della
revisione sorgente locale `d31846e04f5f00fac4b13ddeea11de848f3f4338`, mantenuta dal ramo
`codex/benchmark-archive-v3-narrow-text-durability-20261222` e usata come base esatta della campagna successiva.
Le copie dei risultati vengono rimosse dal checkout corrente. Il rapporto,
i log di verifica, le impronte e i comandi rimangono nel checkout.
Il [registro delle campagne](../../benchmark-retention.json) identifica
le due campagne accettate più recenti. Il
[manifesto originale](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/SHA256SUMS) riporta le impronte
dei file originali.

I comandi seguenti recuperano i dati e il manifesto originali in una directory temporanea.

```sh
archive_dir=$(mktemp -d "${TMPDIR:-/tmp}/glifistore-narrow-text.XXXXXX")
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-raw.jsonl.gz > "$archive_dir/paired-raw.jsonl.gz"
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-summary.csv > "$archive_dir/paired-summary.csv"
git show 07b0ef413875d81167f2eb060b1f56134d8b42a4:engineering/evidence/native-v3-narrow-text-durability-2026-12-22/SHA256SUMS > "$archive_dir/SHA256SUMS"
```

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md), [statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/paired-raw.jsonl.gz) e [validazione offline](validator.log).
- [Ambiente e identità sorgenti/binari](environment.json),
  [comandi](commands.jsonl), [esito](outcome.json),
  [manifesto precedente](prior-source-sha256.txt) e
  [manifesto candidato](candidate-source-sha256.txt).
- [Ricostruzione delle modifiche](candidate-source.patch.gz),
  [riproduzione](commands.txt), [impronte degli strumenti](tooling-sha256.txt),
  comandi di compilazione [precedenti](prior-compile-commands.json.gz) e
  [candidati](candidate-compile-commands.json.gz).
- [Build Release](release-build.log.gz), [test Release](release-tests.log),
  [controllo breve finale](final-smoke-validator.log),
  [ammissione al gate protetto](protected-admission.log),
  [formato](format.log) e [assurance](assurance.log).
- [Validazione isolata narrow](narrow-pilot-validator.log),
  [diagnostica preintegrazione](preintegration-diagnostic.log),
  [test nativo WAL sperimentale](sparse-wal-native.log) e
  [patch intermedia respinta](preintegration-source.patch.gz).
- Controlli storici intermedi [fixture mirate](focused-release-tests.log),
  [lettore corretto](reader-tests.log), [fixture integrate intermedie](final-focused-tests.log),
  [test narrow](narrow-tests.log) e [pulizia preintegrazione](preintegration-cleanup.log).
- [ASan/UBSan](asan-tests.log), [build ASan/UBSan](asan-build.log.gz),
  [analisi statica](analyze-build.log.gz),
  [inventario ThreadSanitizer](tsan-inventory.log) e log dei test race
  effettivamente conservati.
- [Policy documentale](documentation.log), [workflow](workflows.log),
  [build Doxygen](doxygen-build.log), [pubblicazione Doxygen](doxygen-publication.log),
  [retention](retention-publish.log) e [pulizia](cleanup.log).

Il protocollo appaiato alterna sorgente precedente e
candidato per delta e consolidato e il riferimento SQL esterno sullo
stesso host. Input, impostazioni di durabilità, confini di misura e
oracoli rimangono comuni. Il rapporto riporta mediane dei singoli bracci,
rapporti appaiati e intervalli osservati. Latenze individuali, throughput,
I/O, CPU, RSS ed energia conservano i rispettivi confini di misura.

## Decisioni algoritmiche

### Ammissione in lettura con sidecar WAL esistente vuoto

Un owner nativo con main integro, anchor uguali e WAL già esistente vuoto
può completare l'apertura dopo i verificati extent, RootSet, Reserve e
predecessore e la sincronizzazione della directory. La sincronizzazione
del preciso descrittore WAL rimane un'obbligazione privata del writer.
Il primo commit che supera l'ammissione completa la esegue prima di
armare, ridimensionare o scrivere WAL e prima di cedere il gate del file.
L'esito positivo estingue l'obbligo. Un errore a questo punto è una
reiezione definita, con owner sano e obbligo pendente per il retry.
Creator, sidecar appena creato, WAL incompleto e replay completo
conservano le rispettive sincronizzazioni originarie.

Lo stato aggiuntivo è un booleano per owner. L'apertura eleggibile può
risparmiare un'azione sincrona, che il primo write ammesso deve saldare.
Il costo delle verifiche di apertura, i trasferimenti O(FP) per F frame
di P byte e i quattro confini armati di durabilità rimangono quelli
del protocollo V3. Misurare separatamente la latenza di apertura e
quella del primo commit, includendo i casi di recovery e retry.
[ADR 0071](../../../docs/adr/0071-v3-defer-empty-wal-sync.md) ·
[Modello](../../../docs/spec/models/v3-file-foundation.md#existing-empty-wal-read-admission).

### Decisione sperimentale respinta sul trasporto WAL

La prova di un piano residente fino a 32 pagine ometteva soltanto
padding a zero già validato. Manteneva le posizioni logiche dei frame,
il footer, i checksum e le sincronizzazioni canoniche. Le prove native
di equivalenza byte per byte e ai cut di errore sono passate. Un witness
a tre frame ha ridotto i byte di write richiesti al WAL da 49.384 a
12.520. L'allocazione fisica su APFS dopo sync era 53.248 byte in
entrambe le forme.

La prima campagna integrata, con manifesto candidato
`7bd745226f41fd5727f1c6b0f1b51271092f55b6a3b47c2c6e2a5b5ebf7b2d78`,
è stata respinta dall'inventario finale dei sorgenti. La sincronizzazione
del workspace Documents ha aggiunto tredici filename duplicati durante
la misura. Tutti gli hash originali attestati sono rimasti identici.
La diagnostica è conservata e i grezzi intermedi sono stati rimossi.

Nelle tre coppie del controllo CRUD intermedio su 1.000 righe e cento
iterazioni, le scritture attribuite al processo salivano da 260.329.472
a 264.486.912 byte in delta e da 260.907.008 a 264.994.816 byte in
consolidato. I rapporti appaiati mediani erano 1,01594
[1,01579–1,01599] e 1,01572 [1,01565–1,01584]. Anche il CPU di sistema
cresceva nelle mediane appaiate del 2,7% e del 4,2%, con tassi di
servizio writer misto e latenze di commit singolo pressoché invariati.
Questi dati provengono dal candidato integrato intermedio respinto e
costituiscono osservazioni diagnostiche. La separazione causale e la
misura del traffico fisico di dispositivo richiederebbero altri controlli.

ADR 0073 è stato respinto e il writer sperimentale con le sue fixture
è stato rimosso. Il candidato finale usa il normale trasporto WAL a
frame completi, con estensione logica, checksums e ordine di
sincronizzazione originari. Le misurazioni finali includono le restanti
ottimizzazioni e l'ammissione TEXT estesa al consolidato privo di
segment manifest.
[ADR 0073](../../../docs/adr/0073-v3-sparse-canonical-wal.md) ·
[Modello](../../../docs/spec/models/v3-bulk-commit-transfer.md) ·
[Diagnostica](preintegration-diagnostic.log) · [Test nativo](sparse-wal-native.log).

### Finestre native di overflow

Una lettura di valore può acquisire in un'unica operazione privata fino
a otto pagine overflow consecutive, già identificate dall'indice
immutabile verificato. Tutti gli indirizzi prospettici devono rispettare
la geometria, il range richiesto, il remaining budget e l'ammissione
snapshot. Le quote, l'envelope, l'owner, il ruolo, l'ordinale e l'estensione
vengono verificati quando la singola pagina logica viene raggiunta.
Una lettura combinata respinta scarta il suo scratch e ripete la lettura
singola del punto raggiunto senza un addebito duplicato. Il percorso a
callback, la frammentazione e le finestre corte conservano il lettore
ordinario. Tutti i borrow terminano sincronicamente con il valore.

Per P chunk richiesti di dimensione pagina e B byte copiati, il lavoro
rimane O(P · dimensione pagina + B), incluso ogni controllo di pagina.
Una sequenza interamente contigua richiede al più `ceil(P/8)` chiamate
chunk riuscite. La frammentazione può richiedere P chiamate. Un tentativo
fallito abbandona le finestre per quel valore. Il prefisso prospettico e
lo scratch sono limitati a otto riferimenti e 128 KiB rispettivamente,
indipendenti dalla lunghezza del valore e senza ritenzione al ritorno.
Le verifiche misurano il trasferimento completo e il primo errore su
prefisso, con budget, geometria e owner esatti.
[ADR 0072](../../../docs/adr/0072-v3-bounded-overflow-read-windows.md) ·
[Modello](../../../docs/spec/models/v3-overflow-leaf.md#bounded-native-read-windows).

### Carrier BIGINT stretto con una lane eccezionale

La forma GRC3 modo tre ammette C colonne BIGINT NOT NULL entro il
limite inline, C ≥ 8, con al massimo un valore fuori dal dominio
signed int16. Il prefisso comune codifica l'ordinale eccezionale da
uno oppure zero. Conserva C parole little-endian da 16 bit, placeholder
a zero nell'eventuale posizione eccezionale e la parola signed a 64 bit
completa in coda. La lunghezza è `8 + 2C + 8E`, `E ∈ {0,1}`, rispetto a
`8 + 4C` del carrier compatto a 32 bit. Due eccezioni ricadono nella
codifica compatta o tagged ordinaria. Il writer diretto di replacement
singolo conserva la propria codifica tagged. Il decoder prova schema,
extent, modo, ordinale, placeholder e dominio dell'eccezione prima di
esporre i signed lane. Il budget logico continua a essere di nove byte
per cella. I witness di mutazione preservano l'uguaglianza signed.

Con C lane il tentativo e il fallback costano O(C) tempo e scratch
limitato alla larghezza inline. La sola eccezione usa stato costante.
Il kernel ARM64 verifica l'esatto restringimento per gruppi di lane e
allarga i valori nel decoder. Il tail scalare conserva gli stessi bit.
La validazione della geometria di un carrier ammesso costa O(1), poiché
i pattern signed ordinari sono tutti validi. La materializzazione costa
Θ(C), la proiezione di K ordinali ammessi Θ(K) e il confronto con un
witness completo O(C). Page planning, WAL, versioni e limiti utilizzano
la reale estensione e la quota logica. I decoder correnti leggono i modi
precedenti. Un reader precedente declina modo tre quando lo raggiunge.
[ADR 0074](../../../docs/adr/0074-v3-narrow-bigint-rows.md) ·
[Modello](../../../docs/spec/models/v3-narrow-bigint-rows.md).

### Range ordinato su chiave primaria TEXT

Una scansione nativa completa durante la verifica di un lookup primario
assente o di un range blocking ammesso può conservare la prova di ordine
bytewise strettamente crescente di una chiave primaria unaria TEXT NOT
NULL, con chiavi di meno di 64 byte e RowId live consecutivi. Ogni riga
mantiene le verifiche di tutte le lane, le quote e la propria versione.
Sono ammessi i record row-only anche se il descrittore è logicamente
consolidato e la scansione prova l'intero extent consolidato. Il binding
conserva solo due copie bounded delle chiavi estreme, il
primo RowId, il conteggio e le quote fisiche osservate, sotto l'esatto
owner e generazione. Una scansione incompleta, inversione, chiave lunga
o gap invalida la prova.

Una domanda sullo stesso owner, con proiezioni dirette e ordinamento
crescente sulla chiave, può risolvere i bound estremi e confermare key
hit candidati dell'indice sull'effettiva riga verificata. Un endpoint
interno assente usa una ricerca binaria dei RowId già provati. Una seek
e la traversata consecutiva possiedono al più 128 righe, con 1 MiB di
byte candidato e 4.096 richieste pagina speculative indipendenti. Il
piano verifica l'intera quota logica di sette unità per riga sorgente,
la quota di proiezione e byte per ogni match e il costo dell'ordinamento
nativo delle chiavi brevi. L'output restituisce la finestra originale.
Ogni lettura speculativa o ammissione rifiutata lascia il cursore ordinario
e la quota logica intatti. L'owner storico conserva la propria prova.
Riapertura, aggiornamento o cancellazione richiedono un owner esatto.

Per N righe, K < 64 byte di chiave e altezza H della directory, la prova
aggiunge O(NK) lavoro sulla traversata già raggiunta e stato costante.
Il lookup interno da indice usa le sue visite e una verifica di riga.
Il caso generale usa O(log(N+1) · H) visite di directory, oltre ai byte
decodificati durante le probe e nelle M righe selezionate. Il costo
successivo alla seek segue M entro il cap. Il fallimento aggiunge solo
il prefisso privato limitato prima della scansione originale.
[Modello](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md#completed-short-text-primary-order-observation).

### Ordinamento owning di tutte le colonne TEXT

Una proiezione identica all'intera riga con almeno una colonna TEXT,
ORDER BY blocking, senza predicati, paginazione SQL, DISTINCT o
aggregati e con API owning, deve possedere tutti i payload al successo.
L'output finale diventa direttamente l'owner privato delle righe mosse
dal cursore. Restano le ammissioni per riga, cella, byte e lavoro nel
medesimo ordine. Il normale sort delle Row invoca la comparazione
qualificata, inclusi NULL, chiavi equivalenti e primo errore di lavoro.
Le API a pagine, i risultati ritagliati e il sort denso BIGINT
conservano i propri percorsi di staging.

Con N righe, C colonne e B byte di payload, la visita e ammissione
costano O(NC+B), oltre al sort. La Row trasferisce il suo payload. L'owner finale
usa lo spazio ammesso da row/cell/byte cap e crescita della vector. La memoria supplementare include la riga
corrente e lo stack del sort. Per un risultato che avrebbe promosso il
payload elimina O(B+NC) lavoro di scratch encode/decode e trasferimento
oltre alla ritenzione duplicata delle chiavi. RSS e latenza si misurano sull'output completo.
[Modello](../../../docs/spec/models/v3-paged-statement-results.md#complete-owning-ordered-text-result).

## Risultati principali

Le tabelle riportano mediane indipendenti per braccio. Per tutti i
rapporti appaiati, spread, latenze e contatori si veda il rapporto completo.
Dimensioni e RSS sono in MiB binari.

### Scala durevole

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| 1.000 × 3, file, MiB | 0,328 → 0,328 | 0,594 → 0,594 | 0,020 |
| 1.000 × 3, picco RSS, MiB | 8,453 → 8,484 | 8,828 → 9,000 | 6,953 |
| 1.000 × 3, commit e checkpoint, ms | 15,505 → 15,426 | 15,387 → 17,232 | 8,353 |
| 1.000 × 3, riapertura, ms | 3,773 → 0,256 | 3,609 → 0,366 | 0,732 |
| 10.000 × 3, file, MiB | 1,125 → 1,125 | 2,312 → 2,312 | 0,121 |
| 10.000 × 3, picco RSS, MiB | 9,766 → 9,797 | 10,766 → 10,750 | 7,422 |
| 10.000 × 3, commit e checkpoint, ms | 19,382 → 20,420 | 20,439 → 19,340 | 8,063 |
| 10.000 × 3, riapertura, ms | 3,816 → 0,220 | 4,587 → 0,222 | 0,673 |
| 10.000 × 30, file, MiB | 2,156 → 1,594 | 3,594 → 3,031 | 0,895 |
| 10.000 × 30, picco RSS, MiB | 12,812 → 12,250 | 14,719 → 14,031 | 8,812 |
| 10.000 × 30, commit e checkpoint, ms | 22,995 → 23,057 | 22,864 → 23,037 | 11,961 |
| 10.000 × 30, riapertura, ms | 4,580 → 0,234 | 3,793 → 0,221 | 0,742 |
| 100.000 × 30, file, MiB | 19,516 → 14,281 | 32,609 → 27,375 | 8,969 |
| 100.000 × 30, picco RSS, MiB | 14,547 → 14,438 | 15,469 → 15,344 | 11,688 |
| 100.000 × 30, commit e checkpoint, ms | 86,230 → 79,415 | 84,198 → 79,573 | 32,340 |
| 100.000 × 30, riapertura, ms | 4,211 → 0,269 | 4,715 → 0,253 | 0,821 |
| 1.000.000 × 30, file, MiB | 193,188 → 143,344 | 323,125 → 273,281 | 89,723 |
| 1.000.000 × 30, picco RSS, MiB | 14,672 → 14,453 | 15,203 → 15,031 | 11,891 |
| 1.000.000 × 30, commit e checkpoint, ms | 651,212 → 603,991 | 673,973 → 611,823 | 122,812 |
| 1.000.000 × 30, riapertura, ms | 6,020 → 0,349 | 3,892 → 0,401 | 0,998 |

Al milione × 30 il main file diminuisce di 49,844 MiB in entrambi i
layout, pari al 25,8% e al 15,4%. L'estensione logica risultante è pari
a 1,60 e 3,05 volte quella del riferimento. Il commit e checkpoint
scendono del 7,3% e 9,2% tra le mediane, con rapporti appaiati 0,928
[0,889–0,928] e 0,890 [0,889–0,951]. Rimangono 4,92 e 4,98 volte il
tempo del riferimento. Al controllo da 1.000 righe il consolidato
presenta un commit/checkpoint più lento (15,387→17,232 ms) e una
riduzione del caricamento completo. Le configurazioni a tre colonne
mantengono la stessa estensione, secondo l'ammissione del nuovo carrier.
Ogni ack nativo comprende installazione main e ritiro durevole WAL.
Il primo commit dopo una riapertura deve saldare il sync differito.
La sua latenza end-to-end richiede una misura dedicata.

### Contatori e query al milione × 30

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Allocazione fisica, MiB | 208,109 → 144,109 | 336,109 → 288,109 | 96,062 |
| Scritture attribuite, MiB | 864,113 → 714,348 | 1.537,527 → 1.387,762 | 201,715 |
| Caricamento SQL, righe/s | 346.557 → 348.680 | 345.111 → 350.879 | 306.817 |
| Caricamento completo, righe/s | 282.746 → 287.984 | 200.187 → 203.857 | 295.803 |
| COUNT ripetuto P50, µs | 1,333 → 1,333 | 1,292 → 1,125 | 24.564,500 |
| Prima ricerca puntuale, µs | 89,625 → 87,208 | 158,416 → 164,583 | 94,500 |
| Ricerca puntuale ripetuta P50, µs | 2,209 → 2,666 | 2,500 → 2,167 | 22,250 |
| Prima SUM filtrata, ms | 96,127 → 84,158 | 75,535 → 71,835 | 59,915 |
| Prima finestra ordinata, µs | 189,292 → 170,292 | 346,417 → 357,333 | 177,625 |
| Rollback, µs | 62,958 → 60,834 | 65,125 → 62,541 | 24,666 |

Le scritture attribuite scendono del 17,3% e del 9,7%. L'allocazione
fisica diminuisce del 30,8% e 14,3%. Il caricamento SQL supera il
riferimento, mentre tutte le fasi raggiungono 288 mila e 204 mila
righe/s contro 296 mila. Alla riapertura il delta scende da 6,020 a
0,349 ms (17,3 volte) e il consolidato da 3,892 a 0,401 ms (9,7 volte)
contro 0,998 ms. I rapporti appaiati di riapertura sono 0,061
[0,058–0,071] e 0,103 [0,079–0,140]. Il COUNT ripetuto conserva
l'ordine del microsecondo. Il point ripetuto delta ha un rapporto
appaiato 1,056 [1,016–1,280] e mediana crescente da 2,209 a 2,666 µs.
Il primo point consolidato cresce da 158,416 a 164,583 µs. Sono
controlli di regressione da ripetere insieme alla prima SUM filtrata.

### Accessi TEXT

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| 1.000 righe, range ordinato P50, µs | 326,646 → 70,626 | 325,583 → 66,708 | 16,334 |
| 1.000 righe, point hit P50, µs | 29,291 → 28,625 | 29,146 → 28,584 | 6,000 |
| 1.000 righe, point miss P50, µs | 11,396 → 11,250 | 11,458 → 11,188 | 4,250 |
| 10.000 righe, range ordinato P50, µs | 3.022,792 → 70,750 | 3.076,854 → 71,209 | 17,604 |
| 10.000 righe, point hit P50, µs | 30,708 → 31,896 | 30,958 → 31,042 | 7,208 |
| 10.000 righe, point miss P50, µs | 12,917 → 13,396 | 13,042 → 13,021 | 4,666 |
| 10.000 righe, uguaglianza senza indice P50, ms | 2,928 → 2,952 | 2,979 → 2,919 | 0,503 |
| 10.000 righe, LIKE senza indice P50, ms | 3,590 → 3,547 | 3,540 → 3,561 | 0,974 |

Il range su 10.000 righe scende da 3.022,792 a 70,750 µs e da
3.076,854 a 71,209 µs (42,7 e 43,2 volte tra mediane). I rapporti
appaiati 0,0234 [0,0231–0,0239] e 0,0231 [0,0227–0,0232] sono
coerenti tra le coppie. Il riferimento impiega 17,604 µs.
La prova dell'ordine appartiene allo stesso owner già verificato e le
misure includono il pattern con lookup e intervalli successivi.
Point, uguaglianza e LIKE senza indice rimangono divari significativi.

### 1 GiB di TEXT partizionato

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Caricamento, s | 5,179 → 5,183 | 14,605 → 16,287 | 6,776 |
| Scansione con riapertura, s | 1,250 → 0,451 | 3,333 → 1,368 | 0,450 |
| Riaperture, s | 0,148 → 0,009 | 0,330 → 0,032 | 0,018 |
| Nucleo della scansione, s | 1,016 → 0,348 | 2,912 → 1,246 | 0,327 |
| Totale, s | 6,430 → 5,634 | 17,938 → 17,655 | 7,226 |
| Picco RSS, MiB | 54,250 → 56,281 | 55,203 → 56,391 | 45,672 |
| Scritture attribuite, MiB | 5.905,750 → 4.881,500 | 10.769,613 → 9.755,875 | 2.084,250 |
| CPU processo, s | 4,555 → 3,852 | 8,524 → 7,624 | 5,856 |
| Energia attribuita, J | 3,458 → 2,927 | 6,388 → 5,698 | 7,160 |
| File principali, MiB | 1.287,000 → 1.287,000 | 2.570,000 → 2.570,000 | 1.028,250 |

La scansione completa delta raggiunge 0,451 s contro 0,450 s del
riferimento. In consolidato scende da 3,333 a 1,368 s, pari a circa
3,04 volte il riferimento. Le sole riaperture e il nucleo della scansione
migliorano separatamente. Le scritture attribuite scendono di circa
1.024 e 1.014 MiB. Il picco RSS aumenta di 2,031 e 1,188 MiB.
Il consolidato osserva un caricamento più lungo dell'11,5%, mentre il
tempo totale scende dell'1,6%. Il delta riduce il totale del 12,4%.
Sono 8.192 valori in 32 partizioni da 32 MiB, una coppia per layout e un
controllo separato da 32 MiB. Occorrono altre coppie per stimare la
variabilità e la regressione di caricamento consolidato. La precedente
campagna da 17 GiB costituisce un distinto controllo storico oltre RAM.
La cache del filesystem è gestita dal sistema operativo.

### Concorrenza, mutazioni, analitico e recupero

| Indicatore | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Read-only 8 client, op/s | 295.149 → 296.781 | 246.818 → 237.739 | 361.859 |
| Read-only 8 client, P99 µs | 129,750 → 142,667 | 164,208 → 187,125 | 89,208 |
| Read-only 8 client, RSS MiB | 10,484 → 10,453 | 12,531 → 12,469 | 8,328 |
| Mixed 8 client, writer con checkpoint, op/s | 63,40 → 65,35 | 63,69 → 62,57 | 250,72 |
| Mixed 8 client, P99 letture, µs | 523,959 → 596,500 | 669,541 → 649,375 | 119,292 |
| UPDATE singolo durevole P99, ms | 22,779 → 20,574 | 20,471 → 20,226 | 18,071 |
| INSERT singolo durevole P99, ms | 21,470 → 21,642 | 21,745 → 20,854 | 16,633 |
| DELETE singolo durevole P99, ms | 19,904 → 19,948 | 20,814 → 21,848 | 16,946 |
| Scansione 100.000 righe, ms | 11,076 → 11,038 | 11,785 → 13,119 | 11,026 |
| Ordinamento 100.000 righe, ms | 23,315 → 23,312 | 24,864 → 25,075 | 33,778 |
| JOIN raggruppato 100.000 righe, ms | 29,599 → 29,407 | 30,427 → 30,998 | 23,481 |
| JOIN a tre relazioni, µs | 135,625 → 137,875 | 196,084 → 208,167 | 43,125 |
| ROW_NUMBER 128 righe, µs | 95,625 → 96,083 | 124,042 → 127,667 | 137,250 |
| Analitico, RSS MiB | 36,859 → 36,891 | 28,781 → 37,312 | 26,578 |
| Recupero parent 10.000 righe, ms | 7,047 → 1,976 | 6,431 → 2,198 | 10,588 |

A otto lettori il delta raggiunge l'82% e il consolidato il 66% del
throughput del riferimento. I P99 aumentano, con rapporti appaiati
1,196 [0,932–1,343] e 1,140 [0,968–1,289]. Nel misto, il writer resta
circa un quarto del riferimento e il P99 delle letture resta un divario.
La cadenza del riferimento include il checkpoint a fine carico,
mentre l'ack nativo comprende il commit completo. La DELETE singola
consolidata mostra P99 1,050 [0,986–1,146] rispetto alle coppie precedenti.

A 100.000 righe il picco RSS analitico consolidato ha un rapporto
appaiato 1,296 [1,003–1,299]. I tre picchi precedenti sono 28,781,
28,750 e 37,188 MiB, quelli candidati 37,312, 37,344 e 37,312 MiB.
La variazione osservata richiede verifica della causa. La scansione
consolidata e la JOIN a tre relazioni hanno mediane più alte. La scansione
delta rimane vicina al riferimento e l'ordinamento completo e l'istruzione
ROW_NUMBER breve sono più rapidi in entrambi i layout al profilo maggiore.
Il raggruppamento e la JOIN a tre relazioni mantengono divari residui.
Il recovery parent impiega 1,976 e 2,198 ms contro 10,588 ms, con lo
stesso oracolo di ripristino del processo. CPU, energia e traffico di
scrittura sono attribuiti al processo. I contatori di dispositivo
richiedono una misura dedicata.

## Verifiche integrate e priorità residue

La verifica Release finale nell'area nativa ha superato 113 test, con
nuovo guard per il TEXT consolidato privo di segmento e rimozione del
writer sparse sperimentale. Le verifiche intermedie separate riportano
la correzione delle fixture di errore overflow e pubblicazione
concorrente, prima del candidato integrato finale. Il gate prestazionale
richiede il build macOS 26B131, mentre l'host usa 26C62. La sua
ammissione è inconcludente.

ASan/UBSan ha superato tutti i 113 test senza segnalazioni. Le due
selezioni ThreadSanitizer coprono tutte le 35 voci dell'inventario,
32 nella prima e tre aggiuntive nella seconda, oltre alla fixture
nativa di formato ripetuta. Tutte sono passate nei timeout originali.
I casi `paged_execution`, `paged_ranking_coordinates` e
`paged_group_coordinates` hanno impiegato rispettivamente 56,98,
44,48 e 46,16 s.
Il caso `durable_read_overlap` copre le finestre concorrenti e gli esiti
di fault deterministici in 0,74 s. L'analisi statica nativa
ha superato tutti i target abilitati con LLVM 23.1.7. Il candidato
produttivo e le fixture misurate hanno conservato la loro identità durante
le verifiche finali. I log di assurance, policy documentale, Doxygen,
integrità e pulizia sono collegati all'inizio del rapporto.

Le priorità successive riguardano il commit durevole e il traffico di
scrittura, le code di latenza concorrenti, la scansione TEXT consolidata,
i lookup TEXT, le JOIN a più relazioni e la residenza analitica.
Conservare la riapertura e il range TEXT già misurati tra i controlli.
Fairness, perdita fisica di alimentazione e conformance SQL:2023 completa
richiedono qualificazioni distinte.
