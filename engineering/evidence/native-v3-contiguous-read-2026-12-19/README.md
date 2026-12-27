# Lettura contigua, cardinalità e staging tipizzato V3

Evidenza `GFS-EVID-NATIVE-V3-CONTIGUOUS-READ-20261219`.
Campagna Release del 19 dicembre 2026 su Apple M4 arm64, macOS 27.3
(26C62), APFS, Apple Clang build 21000503, SDK 270300, libc++ 220106.
Il confronto usa la versione accettata nella [campagna precedente](../native-v3-dense-construction-2026-12-19/README.md).
Il commit di archivio locale `085408cc8f5500aad824b50e36341d01e8ca40d3`
contiene lo stato esatto del braccio precedente. Manifesto di produzione
SHA-256 del braccio precedente
`64e956ca95f3d0c4d838cc637efa74902010a6c7486b332881d5d68f4c832c42`.
Manifesto SHA-256 del candidato finale
`bf597aab142e80739f0fe7e946d3d2b9b601d74cb3f7d75a0a3116ce10816b81`.

## Interventi e obblighi verificati

- La directory delle righe consente una singola discesa verificata alla
  prima identità dell'intervallo. Conserva le posizioni dei padri e consuma
  i locator successivi in ordine. Per K righe selezionate e L foglie
  attraversate, il percorso richiede O(H+L) pagine di directory con altezza
  H limitata. In precedenza richiedeva K percorsi indipendenti. Ogni
  locator, ruolo, generazione, posizione, chiave e valore selezionato
  resta verificato. Il tentativo ha limiti indipendenti e viene scartato
  prima di qualsiasi addebito SQL se una verifica fallisce. Le finestre
  dirette sono ammesse anche a tre colonne. La soglia del decoder ordinario
  selettivo continua a dipendere dalla larghezza. [Modello delle finestre](../../../docs/spec/models/v3-paged-ordered-and-aggregate-select.md) ·
  [Cursore della directory](../../../docs/spec/models/v3-row-cursor.md).
- La scansione completa selettiva di un file riaperto può stabilire una
  prova osservata per una finestra successiva diversa. La prova verifica
  tutte le celle inline o l'intero dominio dei blocchi raggiunti, le
  identità consecutive, la revisione e il layout puro. Si applica alla
  stessa binding nativa registrata e richiede almeno i limiti di visita,
  byte e pagine del passaggio precedente. La prima lettura del file
  riaperto segue la scansione ordinaria. La prova osservata ha metadati
  costanti e conserva la distinzione dalla prova canonica di pubblicazione.
  [Modello dei JOIN](../../../docs/spec/models/v3-paged-joins.md).
- COUNT star terminale usa la cardinalità della costruzione canonica
  riconosciuta quando i limiti di directory, manifest, visite e celle
  ammettono la completa verifica ordinaria. La cache del conteggio
  richiede anche il proprietario effettivo dell'epoch e limiti almeno
  pari a quelli ammessi al momento della lettura. Il binding della query
  identifica l'assenza di celle da leggere e salta la preparazione del
  decoder proiettato. Gli altri aggregati conservano le riletture e i
  limiti originali. [Modello della sorgente](../../../docs/spec/models/v3-paged-table-read.md).
- Le pagine directory native passano una sola volta dalla verifica CRC
  dell'involucro e dal controllo completo del corpo. La callback generica
  mantiene la verifica completa dei byte forniti. L'iteratore individuale
  restituisce direttamente il locator ammesso, mentre il conteggio
  completo usa una visita sincrona delle foglie. Il lettore dei record
  alloca il suo buffer privato alla prima richiesta di una pagina record.
  [Modello delle pagine](../../../docs/spec/models/v3-row-pages.md).
- L'estensione della transazione privata riutilizza la verifica esatta
  degli argomenti posizionali BIGINT e del lavoro SQL. I valori ammessi
  alimentano direttamente il frame privato tipizzato con un buffer di
  una riga. Il consolidamento ordinario riusa il flusso di celle verificato
  del record, con decodifica nativa per i segmenti e fallback ordinario.
  Grado, identità, quozienti di capacità, checksum, ordine del primo errore,
  validazione delle chiavi e ripristino del prefisso restano condivisi.
  Una verifica delle chiavi BIGINT unarie legge il frame completo e copia
  la singola chiave. L'inversione riattiva l'ordinamento ordinario. La
  verifica di alias impedisce di invalidare la sorgente durante un append.
  [Righe private](../../../docs/spec/models/v3-private-sql-rows.md) ·
  [Transazioni private](../../../docs/spec/models/v3-private-paged-sql.md).

La prima variante diagnostica aveva ancora il vincolo di otto colonne per
l'intera strategia diretta e la preparazione della proiezione vuota impediva
l'ammissione del conteggio canonico nel normale percorso SQL. Il controllo
sui carichi piccoli ha inoltre rilevato un incremento nelle mediane delle
cinque chiamate ripetute della ricerca puntuale larga. Il manifesto di
quella variante era `6891eb5900657f270495a2cdb5350645ca2ab153841058bedb2718a746a0465a`.
L'integrazione finale ha corretto entrambi i punti di dispatch, ridotto
l'allocazione del cursore e aggiunto la verifica effettiva del proprietario
e dei limiti del conteggio trattenuto. Le osservazioni accettate della
campagna sono state ripetute sul manifesto finale.

## Risultati

[Report storico completo delle misure native](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/results.md).

La scala principale contiene 85 osservazioni con confronto durevole
su cinque forme da 1.000×3 a 1.000.000×30. Sono state inoltre validate
150 osservazioni di ammissione, 80 al limite della soglia, 20 delle finestre
isolate, 40 dei JOIN, 26 del planner privato e 80 delle interrogazioni
ripetute. Le **481 osservazioni** provengono dai due manifesti indicati
sopra. Il verificatore ricostruisce i risultati e i rapporti appaiati dai
dati grezzi. I comandi conservano gli eseguibili, gli archivi nativi e i
controlli delle impronte. Le letture ripetute della scala principale sono
le mediane delle cinque chiamate dopo la prima.

| Carico durevole 1.000.000 × 30 | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Caricamento SQL | 4,153 → 2,852 s | 4,169 → 2,905 s | 3,181 s |
| COUNT iniziale | 50,17 ms → 114,50 µs | 43,71 ms → 123,58 µs | 24,50 ms |
| COUNT ripetuto | 1,08 → 1,21 µs | 1,08 → 1,25 µs | 23,67 ms |
| SUM filtrata iniziale | 169,94 → 153,10 ms | 114,19 → 114,84 ms | 60,09 ms |
| COUNT per gruppo iniziale | 173,77 → 156,24 ms | 120,50 → 118,31 ms | 211,77 ms |
| Prima finestra ordinata di 128 righe | 2,335 → 0,195 ms | 2,754 → 0,671 ms | 0,173 ms |
| Finestra ripetuta | 34,42 → 33,83 µs | 32,46 → 33,96 µs | 137,54 µs |
| Primo JOIN a 16 chiavi dopo la finestra | 73,33 → 69,96 µs | 76,88 → 70,17 µs | 42,25 µs |
| Commit e checkpoint | 1,187 → 1,162 s | 1,151 → 1,147 s | 0,123 s |
| Consolidamento | — | 3,248 → 2,223 s | — |
| Picco RSS | 13,34 → 13,42 MiB | 14,27 → 14,16 MiB | 11,72 MiB |

Nelle tre coppie a un milione di righe, la mediana dei rapporti del primo
COUNT equivale a un'accelerazione di 438,2× in delta e 354,4× in consolidato.
Il primo COUNT del riferimento richiede rispettivamente circa 214 e 198 volte
la mediana V3. Il caricamento migliora nelle coppie del 31,4% e del 30,3%.
La prima finestra migliora del 91,5% e del 75,5%.

### Ammissione e finestre isolate

Ai confini della soglia del 25%, le ottanta osservazioni comprendono
256 righe con 64 selezionate e 512 righe con 128 selezionate, a tre e trenta
colonne in entrambi i layout. Le mediane appaiate delle prime finestre
variano fra 0,915× e 1,048× a 256 righe e fra 0,778× e 0,916× a 512 righe.
Le forme maggiori sono coperte dalla scala principale e dai controlli
aggiuntivi. Tutti gli intervalli hanno risultati e ordine esatti.

| Controllo isolato 100.000 × 30 | V3 delta prima → dopo | V3 consolidato prima → dopo |
| --- | ---: | ---: |
| Prima finestra dopo pubblicazione | 1,925 → 0,322 ms | 2,265 → 0,611 ms |
| Prima finestra a file riaperto | 16,658 → 15,164 ms | 27,200 → 26,581 ms |
| Seconda finestra disgiunta a file riaperto | 16,564 → 0,190 ms | 26,950 → 0,622 ms |
| COUNT dopo finestra sul proprietario vivo | 4,685 → 0,043 ms | 4,653 → 0,049 ms |
| COUNT come prima lettura del file riaperto | 4,577 → 4,055 ms | 4,585 → 4,085 ms |

Il controllo della seconda finestra disgiunta verifica l'effetto specifico
nuovo della prova osservata, con accelerazioni appaiate di circa 86,8×
e 43,3×. La prima lettura dopo la riapertura stabilisce quella prova mediante
una scansione completa. Nel JOIN isolato a 100.000×30, la prima interrogazione
senza finestra preparatoria migliora da 17,446 a 15,648 ms e da 25,122 a
22,752 ms. Dopo la finestra coprente costa rispettivamente 110,25 e 120,83 µs.
Il planner privato a un milione di righe produce gli stessi byte finali
del braccio precedente. La mediana appaiata della pianificazione e
pubblicazione complessiva varia di +4,95% con sovrapposizione fra le coppie.

### Variazioni delle letture ripetute

La mediana appaiata del COUNT ripetuto della scala principale consolidata
al milione di righe aumenta del 20,1%, da 1,08 a 1,25 µs. L'apertura iniziale
consolidata aumenta del 24,3% in tutte le tre coppie. Le tabelle complete
registrano anche le variazioni sui carichi piccoli. Il controllo isolato
successivo misura 31 chiamate aggiuntive per COUNT e ricerca puntuale su
10.000 righe, a tre e trenta colonne, sia dopo la sequenza stock sia con
ricerca puntuale iniziale. I rapporti delle mediane stabili COUNT variano
fra 0,851× e 1,048×. Per la ricerca puntuale variano fra 0,957× e 1,044×.
I percentili 90 mantengono variabilità, incluso il COUNT consolidato largo
nella sequenza stock (mediana appaiata 2,039× con intervallo comprendente 1).
Questo mantiene distinti i picchi osservati nelle cinque chiamate standard
e il costo stabile delle chiamate successive.

## Qualificazione e limiti

- Release 90/90, ASan/UBSan 90/90 e ThreadSanitizer 25/25, per 205 test
  integrati. Test mirati su malformazioni, estremi signed, budget esatti,
  identità, proprietari, callback, ripieghi e rollback. I consumatori dei
  pacchetti installati Release e Debug hanno completato gli smoke test.
- Analisi statica sui target abilitati e controllo C++23 e formatter di
  213 file nativi superati. Il primo processo di analisi è stato interrotto
  per passare da due a cinque job dopo il completamento delle altre build.
  La stessa directory di build ha completato l'intero target ripreso.
- Il log di disassemblaggio lega gli oggetti Release esatti alle istruzioni
  NEON `ld1`, `tbl`, `umaxv` per i tag BIGINT e alle istruzioni CRC hardware
  `crc32cx` per i checksum. Questi kernel sono riutilizzati nelle nuove
  aperture native e nei flussi tipizzati.
- L'ammissione del contratto protetto resta inconcludente per la build
  macOS 26C62 del Mac usato, mentre il contratto fissa 26B131. Le misure
  appaiate di questa campagna qualificano localmente le forme verificate
  sulla piattaforma effettiva. Restano aperti i gate di rilascio, la
  verifica strutturale e le campagne di fault e durata fisica complete.

## Divario strutturale residuo a 1.000.000 righe × 30 colonne

Le mediane della scala Release finale derivano da tre coppie per layout sulla
stessa macchina Apple M4. Le parentesi nelle colonne V3 indicano il rapporto
tra la mediana V3 e quella del riferimento. Il commit include il ritiro del WAL
in GlifiStore e il checkpoint del riferimento. Il consolidamento V3 avviene
successivamente al commit iniziale e possiede un intervallo di misura proprio.
Lo spazio allocato è la somma dei blocchi attribuiti dal filesystem ai file
presenti nella directory della singola prova. Il picco RSS copre tutto il processo.

| Metrica misurata | V3 delta | V3 consolidato | Riferimento |
| --- | ---: | ---: | ---: |
| Caricamento | 2,852 s (0,90×) | 2,905 s (0,91×) | 3,181 s |
| Commit e checkpoint | 1,162 s (9,46×) | 1,147 s (9,33×) | 0,123 s |
| Consolidamento | — | 2,223 s | — |
| File principale, dimensione logica | 354,98 MiB (3,96×) | 743,92 MiB (8,29×) | 89,72 MiB |
| File della prova, blocchi allocati | 368,11 MiB (3,83×) | 752,11 MiB (7,83×) | 96,06 MiB |
| Picco RSS | 13,42 MiB (1,15×) | 14,16 MiB (1,21×) | 11,72 MiB |

Il caricamento è ora più rapido del riferimento del 10,4% in delta e dell'8,7%
in consolidato, confrontando le mediane. Rispetto al braccio V3 precedente,
la mediana dei rapporti appaiati migliora del 31,4% e del 30,3% per il
caricamento. Il consolidamento migliora del 32,7%. Il commit rimane il
divario principale in latenza, con riduzioni appaiate del 2,1% e dello 0,4%.
Lo spazio logico è identico nei due bracci V3 in entrambe le configurazioni.

### Interpretazione della geometria V3

Le quantità seguenti sono stime geometriche derivanti dalle capacità
nominali dei codec.
Con pagine da 16 KiB, ogni riga delta della fixture occupa 270 byte di celle
BIGINT, 8 byte di prefisso e 20 byte di slot. Una pagina contiene al massimo
54 righe. La directory contiene 48 byte per locator e l'indice BIGINT
20 byte per voce foglia, inclusa la chiave. Il modello di packing calcola
questa distribuzione per il delta completo.

| Componente | Pagine previste | Dimensione logica prevista |
| --- | ---: | ---: |
| Record delta | 18.519 | 303.415.296 byte |
| Directory delle righe, foglie e rami | 2.956 | 48.431.104 byte |
| Indice primario, foglie e rami | 1.233 | 20.201.472 byte |
| Totale dei tre componenti | 22.708 | 372.047.872 byte |

Il totale lascia 180.224 byte, equivalenti a 11 pagine, rispetto ai
372.228.096 byte del file delta misurato. Il consolidamento porta il file
principale a 780.058.624 byte, con un incremento effettivo di 407.830.528
byte. La geometria del nuovo segmento prevede 16.770 pagine per i gruppi
di blocchi colonnari (274.759.680 byte), 3.907 pagine testimone
(64.012.288 byte) e 22 pagine di directory e manifest. Il segmento, le 2.956
pagine della directory e le 1.233 dell'indice sommano 407.781.376 byte. La differenza residua equivale
a tre pagine. L'allocatore corrente mantiene il limite superiore fisico
della generazione precedente. Il recupero esplicito pubblica al massimo
256 crediti per generazione, senza ridurre tale limite. Lo spazio occupato
dalle vecchie pagine contribuisce quindi all'estensione consolidata.

Per la latenza, il controllo isolato della [campagna precedente](../native-v3-dense-construction-2026-12-19/README.md)
ha contato 22.713 immagini di pagina per il planner a un milione di righe.
Il percorso con immagini private scrive la preparazione, la rilegge per
l'ammissione, la rilegge per la codifica del WAL, scrive il WAL e lo
rilegge prima di applicare le immagini al file principale. Per quella
geometria la richiesta teorica di trasferimento ammonta a circa 2,23 GB
complessivi, dei quali circa 1,86 GB nella fase di pubblicazione. Il conto
esclude piccoli metadati, altre letture, spool privato e sincronizzazioni.
Il conto descrive i byte richiesti dalle operazioni native. La scala finale
misura congiuntamente le latenze del supporto, la cache fisica, le
sincronizzazioni e il costo CPU.

## Conservazione e riproducibilità

I quattordici file di osservazioni e statistiche di questa campagna storica
sono conservati nel commit pubblicato `42b34392ded75e1e10c3a2fac1613ef4fefd003d`.
Il contenuto dei file rimossi dal checkout corrente coincide byte per byte
con il commit immutabile e con le impronte originali.
[Manifesto di integrità originale](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/SHA256SUMS).

| Profilo storico | Osservazioni | Riepilogo |
| --- | --- | --- |
| Scala principale | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/scale-results/scale-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/scale-results/scale-summary.csv) |
| Ammissione | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/admission-final-results/scale-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/admission-final-results/scale-summary.csv) |
| Finestre | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/window-results/window-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/window-results/window-summary.csv) |
| JOIN | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/join-results/join-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/join-results/join-summary.csv) |
| Planner privato | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/planner-results/planner-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/planner-results/planner-summary.csv) |
| Letture ripetute | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/warm-results/warm-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/warm-results/warm-summary.csv) |
| Confine di ammissione | [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/admission-boundary-results/admission-boundary-raw.jsonl.gz) | [Statistiche](https://github.com/gipidevdor/GlifiStore/blob/42b34392ded75e1e10c3a2fac1613ef4fefd003d/engineering/evidence/native-v3-contiguous-read-2026-12-19/admission-boundary-results/admission-boundary-summary.csv) |

Il rapporto leggibile, i comandi effettivi, i manifesti e le patch dei due
sorgenti rimangono in questa cartella. Il [registro delle campagne](../../benchmark-retention.json)
identifica le campagne accettate più recenti. Gli otto
file dei risultati della campagna checked-streams sono stati verificati
contro il commit locale immutabile
`085408cc8f5500aad824b50e36341d01e8ca40d3` e rimossi dal checkout corrente.
I collegamenti storici puntano al commit di archivio, conservato nel ref
`codex/benchmark-archive-v3-checked-streams-20261219` pubblicato sul remoto.

La verifica dei metadati di assurance, la policy documentale, actionlint e
la generazione della guida e dell'API Doxygen sono completate. I file di
build, le fixture temporanee e il sito rigenerabile vengono rimossi dopo
la conservazione dei risultati e dei log.
