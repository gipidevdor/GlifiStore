# V3 checkpoint differito, pubblicazione indipendente, indice composto e gruppi tipizzati

Evidenza `GFS-EVID-NATIVE-V3-DEFERRED-HOME-20261223`.
La revisione precedente è il checkpoint locale completo
`44b885394fc28fb303d2b00d9f654b9938e2e2eb`. Il sorgente precedente
ha manifesto SHA-256 `a55e0463409037002e3cfbc0770bb54b14e06684e746108b522c0718fe96086b`.
Il [manifesto candidato](candidate-source-sha256.txt) comprende 206 percorsi,
SHA-256 `86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f`.
La [verifica estesa](candidate-verification-source-sha256.txt) comprende 296 percorsi,
SHA-256 `629412634e1ddca705df792c05e51d73a83baebaabf747c832df06deb2b1f955`.
La [patch integrale](candidate-source.patch.gz) applicata al checkpoint ricostruisce
entrambi i manifesti, come documentato dalla [verifica di ricostruzione](source-reconstruction.log).

## Raffinamenti attuati

- [ADR 0093](../../../docs/adr/0093-v3-deferred-home-checkpoint.md) e
  [modello del checkpoint](../../../docs/spec/models/v3-deferred-home-checkpoint.md).
  Il profilo opzionale conserva un prefisso di al massimo otto redo freschi e
  1 MiB di estensione logica e fisica. Sincronizza il record completo e trasferisce
  le pagine prima dell'acknowledgement; checkpoint e recovery sincronizzano gli
  anchor finali e ritirano il redo. La generazione logica pubblicata e gli anchor
  fisici sincronizzati possono avanzare in momenti distinti. Il lettore risolve
  le pagine principali attraverso lo stesso epoch qualificato. Il recupero
  valida l'intera catena e ogni confine prima del replay. Il nuovo modo WAL 4
  conserva il redo ordinario completo, con compact framing quando ammesso.
- [ADR 0094](../../../docs/adr/0094-v3-independent-exact-hit-publication.md).
  Le sostituzioni exact-hit BIGINT ammesse verificano RowId, valori, versione e
  compatibilità del lavoro SQL anche in presenza di variazioni indipendenti di
  cardinalità. Il group commit può pubblicare fino a otto richieste e 64 coppie
  tabella/chiave disgiunte con una sola autorità e un solo successore.
- [ADR 0095](../../../docs/adr/0095-v3-bigint-pair-primary-index.md).
  Un indice primario persistente per due BIGINT nonnull utilizza un nodo V3
  mode 3, tag 13, grado 2, chiavi lessicografiche signed di 16 byte. Il percorso
  SELECT exact-hit verifica la riga effettiva e i suoi due valori. Le assenze
  conservano la verifica attraverso la directory; gli altri domini composti
  e i file anteriori senza indice persistente conservano le forme ammesse.
  Le ricostruzioni e il recovery mantengono lo stesso catalogo e autorità.
- [ADR 0096](../../../docs/adr/0096-v3-mixed-coordinate-consolidation.md).
  La preparazione esplicita colonnare usa il codec condiviso per coordinate
  esatte e bitmap di validità. In geometria compatibile conserva i gruppi
  puliti con le versioni originali e riscrive quelli sporchi attraverso i
  percorsi qualificati. Il percorso completo copre le geometrie incompatibili.
  TEXT e REAL rimangono nel layout a righe per questo affinamento.

## Archivio delle misure

La campagna storica completa è conservata nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md) `88e0d233f87a8a6aced32d72fda8927cdc5b089a`. I nove file di osservazioni e statistiche sono recuperabili da quel commit. I rapporti, i sorgenti dei probe, i comandi e le evidenze di correttezza rimangono in questo checkout.

## Campagne accettate

[Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md) — 355 osservazioni ordinarie su 25 profili,
3.386 statistiche ricalcolate, 200 osservazioni [writer e checkpoint](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md),
24 [gruppi misti](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md), 27 [indici primari composti](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md).
Totale **606 osservazioni accettate** con verifica dei risultati e riapertura
quando prevista, eseguite in sequenza sullo stesso host Apple M4 arm64, 16 GiB,
macOS 27.3.1 (26C91), APFS. I binari e gli archivi dei tre controlli dedicati
sono attestati dai rispettivi manifesti e dai comandi di link. La matrice
ordinaria ha ricompilato le librerie dalla stesso identico manifesto dei
sorgenti quando il preflight ha rilevato l'eseguibile scale non costruito dal
target all. Le nuove impronte degli archivi sono in [environment.json](environment.json).
Nessuna osservazione della matrice era stata accettata prima della preparazione
del target esplicito; le campagne dedicate conservano i propri hash al termine.

| Carico dedicato | V3 precedente | V3 attuale | Riferimento |
| --- | ---: | ---: | ---: |
| 100k × 3 per tabella, 2 tabelle, 8 writer steady, UPDATE/s con checkpoint, group+COW | 76,49 | 328,06 | 248,72 |
| Stesso carico, group + checkpoint differito | 76,49 | 377,98 | 248,72 |
| 100k × 3 per tabella, 8 writer stale, group + checkpoint differito, UPDATE/s | 65,95 | 240,38 | 204,08 |
| 100k × 3 per tabella, 8 writer stale, conflitti (32 UPDATE) | 32 | 0 | 0 |
| 10k × 3 per tabella, 8 writer steady, group + checkpoint differito, UPDATE/s | 86,70 | 725,90 | 235,21 |
| 100k × 3 per tabella, 1 writer steady, group + checkpoint differito, UPDATE/s | 75,82 | 139,74 | 236,97 |
| 100k × 3, lookup chiave composta esatta (µs) | 37.069,438 | 27,417 | 7,000 |
| 100k × 3, assenza chiave composta (ms) | 36,950 | 12,608 | 0,0056 |
| 1M × 8, consolidamento misto con 32 righe aggiunte (ms) | 1.350,034 | 247,518 | — |
| 1M × 8, pagine aggiunte al consolidamento | 4.838 | 11 | — |

Le 32 scritture UPDATE del profilo multi-tabella con otto writer a cardinalità
stabile richiedono 32 generazioni nel predecessore group+COW e quattro nel
candidato. Il profilo stale aggiunge due mutazioni strutturali indipendenti
per tornata, incluse nei tempi. Tutte le 40 osservazioni candidate stale hanno
zero retry, contro 32 nel precedente. Il rapporto appaiato group+COW/prior
è 4,24× steady e 2,60× stale a 100k righe per tabella. Il profilo con deferred
checkpoint raggiunge 1,16× e 1,41× rispetto al nuovo COW, 1,52× e 1,16× rispetto
al riferimento. Il picco RSS steady/stale a 100k è 15,0/15,3 MiB contro circa
10 MiB del riferimento. Le scritture attribuite diminuiscono rispetto al
precedente, pur superando COW metadati a parità di successori. Il singleton
continua a mostrare un divario nel throughput completo. Le latenze di commit
e di sottomissione sono riportate separatamente nel rapporto.

Il lookup composto a 100k riduce la mediana da 37,069 ms a 27,417 µs (1352×
tra mediane), con un residuo di circa 3,92× sul riferimento. L'assenza resta
costosa: 12,608 ms. Il caricamento seed cambia da 87,545 a 100,960 ms contro
77,745 ms; il file seed da 5,797 a 8,500 MiB contro 2,875. L'UPDATE di una chiave
richiede ancora ricostruzioni (preparazione 83,816→112,527 ms), e il commit con
checkpoint passa da 39,468 a 49,036 ms. Il picco RSS cresce da 13,984 a 14,141 MiB
contro 9,500. Questi costi restano parte del risultato accettato.

La prova mixed a un milione di righe conserva 558 gruppi puliti e tutte le
versioni. Le scritture attribuite diminuiscono da 317.210.624 a 249.856 B. Il
rapporto appaiato di latenza è 0,182 e quello delle pagine è 0,00227. Il picco
RSS cresce da 14,672 a 17,031 MiB. Il caso con transizione geometrica da 7.199
righe usa il percorso completo (43 pagine in entrambi i bracci); le mediane
22,839→15,911 ms mostrano una riduzione, con RSS 11,406→13,688 MiB. Le altre
forme miste, le mutazioni generalizzate e il lavoro di background restano aperte.

Il sistema ordinario a 1M × 30 carica 357.604 e 357.346 righe/s in delta e
consolidato contro 313.204 del riferimento. Il commit e checkpoint completo
richiede 577,641 e 594,486 ms contro 114,163 ms, con picco RSS 15,000 e 15,594 MiB
contro 11,891. Le dimensioni del file sono 129,812 e 240,500 MiB rispetto a
89,723 MiB. Le scritture miste ordinarie con otto client restano a 91,28 e
92,61 op/s contro 250,23. Il singolo controllo del caricamento consolidato da
1 GiB passa da 4,896 a 7,323 secondi contro 6,730; la distribuzione richiede
altre coppie. I profili opzionali sono misurati separatamente dal default.

## Verifica e limiti

La suite Release conclusiva supera 129/129 e il consumer installato. Il
modello finito deferred home enumera 181 stati e 457 transizioni astratte,
con testimoni di catena piena, acknowledgement precedente al checkpoint e
interruzioni dei due anchor. La prova nativa verifica l'append con un'unica
sincronizzazione WAL, la sequenza WMMW con checkpoint di due generazioni,
riapertura su extent parziali, compact e full framing, snapshot precedenti,
cut prima/dopo trasferimenti e sync, retry in-place e riapertura. La revisione
incrociata ha rinforzato l'ammissione delle intestazioni WAL corte prima delle
misure: birth target, coordinate derivate, limiti logici e geometria compact
raggiunta sono controllati. I test includono mutazioni dei campi raggiunti e
preservazione esatta di entrambi i file sul rigetto. Nessuna misura provvisoria
è stata accettata sul codice anteriore a questa correzione.

La suite ASan/UBSan finale supera 129/129 test e il consumer installato.
Il profilo ThreadSanitizer integrato supera 49/49 casi, senza diagnostiche di race.
Tutti i target abilitati di analisi statica passano con LLVM 23.1.7; i probe
dedicati superano le verifiche statiche sui propri comandi nativi. Le due
prove TSan supplementari del profilo group-deferred, 1.000 righe per ciascuna
di due tabelle e otto writer, completano quattro generazioni UPDATE con zero
conflitti, celle esatte dopo riapertura e prefisso redo differito presente.
Il caso stale aggiunge otto generazioni di mutazioni strutturali indipendenti.
Le [prove fuzz](checked-fuzz-summary.md) eseguono 10.000 input SQL e 594
input paged-file, con sei controlli specifici aggiunti per prefisso differito
e indice composto, zero diagnostiche dei sanitizer e zero artefatti di errore.

La raccolta strumentata di copertura supera tutti i 129 test, con 146 profili
associati correttamente a 49 eseguibili. Sono conservate le singole misure per
sorgente e funzione e le direzioni di ramo modificate non esercitate.
Dopo le misure si è corretta esclusivamente l'attribuzione dei tre nuovi casi
mixed, geometry fallback e nullable in `cmake/QualityChecks.cmake`, nel ramo
`GLIFISTORE_COVERAGE`. La prima raccolta aveva superato tutti i test ma lasciato
tre profili senza assegnazione. La [patch](coverage-mapping.patch) produce il
[manifesto finale di produzione](candidate-final-production-sha256.txt) SHA-256
`0777269b821044a4e739d8867f68c2204a97fa4cebc7f7afa842f8ff6aaa2ffb` e quello
[esteso](candidate-final-verification-sha256.txt) SHA-256
`c3d934f6f2c5d3deeea5cce2967eba234d542025c17b0fce8124c8c0db22377b`.
La ricostruzione di entrambi gli stati è verificata; il validatore della
matrice generale ha ricalcolato le osservazioni dal sorgente misurato.
Gli eseguibili Release sono invariati e i comandi Release, analisi statica e
ThreadSanitizer coincidono; i comandi ASan/UBSan coincidono dopo la
normalizzazione della directory di build. Anche l'inventario TSan è invariato.
La suite Release e il consumer sono stati rieseguiti dopo la correzione.
I [rapporti di copertura](coverage-final-reports.tar.gz) conservano gli ambiti
separati, senza percentuali globali o conclusioni MC/DC.

La qualifica protetta è inconclusiva per build macOS 26C91 rispetto a 26B131
prevista dal contratto. Nessun gate di rilascio o qualificazione fisica è chiuso
con queste sole osservazioni. Restano aperti validazione generale di predicati
ed assenze, group commit arbitrario, checkpoint generalizzato prima del
trasferimento home, registro persistente del retirement, indici secondari e
ulteriori domini composti, mutazioni composte incrementali, IR relazionale
indipendente, optimizer con modello di costo e operatori vettoriali generali,
consolidamento variabile e adattivo in background.
