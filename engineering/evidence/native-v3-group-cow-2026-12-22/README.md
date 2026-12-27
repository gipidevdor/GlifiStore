# V3 group commit, COW metadata intent e consolidamento incrementale

Evidenza `GFS-EVID-NATIVE-V3-GROUP-COW-20261222`.
La revisione precedente è il checkpoint locale
`09592a75dd59c50775326f46dcb464c738d22ab7` del precedente risultato
qualificato. Il worktree di confronto è pulito. Il manifesto precedente
corrisponde al sorgente finale verificato dell'iterazione
[durable prefix](../native-v3-durable-prefix-2026-12-22/README.md), comprese
le sole modifiche di registrazione dei test rispetto alla campagna misurata.
Il confronto standard mantiene gli stessi confini, input e riferimento.
Le opzioni di durabilità sono misurate separatamente su workload ammessi.

## Raffinamenti architetturali

- [ADR 0087 e modello COW](../../../docs/adr/0087-v3-cow-intent.md).
  Il nuovo modo opzionale ammette una coda fresca verificata, con un
  intento metadati da 160 byte e sequenza WAL–main–WAL. Il target già
  trasferito è provvisorio finché la pubblicazione e il ritiro del marker
  non sono sincronizzati. Il recupero determina l'esito con il predecessore
  esatto, le immagini qualificate e il digest su tutti i frame virtuali.
  Il percorso non scrive immagini complete nel WAL. L'apertura a WAL vuoto
  mantiene la verifica rigorosa della coppia di anchor.
- [ADR 0089 e modello del gruppo](../../../docs/adr/0089-v3-bounded-group-commit.md).
  Una coda limitata a otto richiedenti in attesa e otto in servizio permette
  a un leader di validare e unire fino a 64 chiavi disgiunte dello stesso
  schema BIGINT esatto. Ogni richiesta resta titolare del proprio snapshot
  e del set di scritture. Un unico piano COW e un'unica pubblicazione
  confermano i membri ammessi dopo la durabilità. Richieste incompatibili
  utilizzano la sequenza individuale. Le prove deterministiche esercitano
  piena coda con nono writer, rebase di otto snapshot precedenti, chiave
  contesa, fallimento di allocazione e guasti I/O, compresa la combinazione
  con intento COW da 160 byte.
- [ADR 0088 e modello incrementale](../../../docs/adr/0088-v3-incremental-column-groups.md).
  Il consolidamento fisico ammesso riutilizza le pagine colonnari e i
  sottoalberi immutati, scrive i gruppi sporchi e i cammini dei locator
  modificati, preservando RowId, versioni, indice e revisione logica.
  Il guard limita il profilo a schema BIGINT esatto denso, extent e owner
  verificati, fino a otto gruppi sporchi. La scansione di validazione conserva
  i controlli sulle pagine raggiunte. Gli altri schemi o geometrie utilizzano
  il percorso completo.
- [Contratto JOIN](../../../docs/spec/models/relational-joins.md) e
  [autorità della memoria](../../../docs/spec/models/operator-memory-authority.md).
  Gli intermedi di chiavi e ordinali possono utilizzare la stessa riserva
  residente controllata e la stessa sequenza di confronti qualificata. Le
  proiezioni BIGINT dirette con ordinamento ammissibile riusano il percorso
  compatto dell'operatore ORDER BY. I percorsi paginati e ordinari rimangono
  disponibili in caso di forma o credito non ammessi.

Le modalità opzionali restano distinte dal default misurato. Il group
commit generale per storie SQL arbitrarie, la validazione completa di
predicati e assenze, gli indici secondari/compositi persistenti, il motore
vettoriale generalizzato, il reclamation incrementale, il consolidamento
adattivo in background e la qualificazione fisica restano aperti.

## Archivio delle misure

La campagna storica completa è conservata nella [revisione Git immutabile](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md) `44b885394fc28fb303d2b00d9f654b9938e2e2eb`. I dieci file di osservazioni e statistiche sono recuperabili da quel commit. I rapporti, i sorgenti dei probe, i comandi e le evidenze di correttezza rimangono in questo checkout.

## Campagne accettate

Il manifesto SHA-256 del candidato misurato è
`da3cdf1ccfbd8d971d18f527feebce987d036712011324c390633d81e0cb7633`.
La revisione precedente ha manifesto
`0d889121fa35f063f6f29d9bc1eb5d95a3bfa008d57b98ac7636f09ff819c710`.
Il [rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/results.md) conserva i 25 profili di sistema con
355 osservazioni e 3.386 statistiche ricalcolate; i quattro controlli
dedicati aggiungono 240 osservazioni di group commit, 75 bulk COW,
60 di consolidamento incrementale e 200 di JOIN composte. Tutte le 930
misure sono accettate con oracoli indipendenti. Le sei esecuzioni della
[verifica nativa delle richieste I/O](cow-protocol-witness.json) sono un
controllo separato e non costituiscono campioni temporali. Il monitor registra
l'attività del sistema durante le misure e nessuna compilazione concorrente.

| Carico dedicato | V3 ordinario/precedente | V3 candidato | Riferimento |
| --- | ---: | ---: | ---: |
| 10k, 8 writer, op/s totali con checkpoint | 72,22 | 336,08 | 237,74 |
| 100k, 8 writer, op/s totali con checkpoint | 39,92 | 69,50 | 245,79 |
| 100k, 8 writer, sottomissione P50 (ms) | 50,013 | 11,749 | 17,881 |
| 1M × 30 bulk, commit/checkpoint (ms) | 656,149 | 577,346 | 152,791 |
| 1M × 30 bulk, tempo totale (s) | 3,527 | 3,429 | 3,463 |
| 1M × 8, un gruppo aggiornato, consolidamento (ms) | 304,425 | 111,902 | — |
| 20k × 20k USING delta (ms) | 337,455 | 29,400 | 28,334 |
| 20k × 20k NATURAL delta (ms) | 95,581 | 16,937 | 20,886 |

Il group commit con entrambe le ottimizzazioni registra otto generazioni
per 64 aggiornamenti con otto writer, invece delle 64 generazioni del
percorso ordinario. Su 10k il rapporto appaiato di throughput è 4,683×.
Su 100k è 1,742× e le scritture attribuite diminuiscono da 9.961.472 a
1.998.848 B, contro 1.904.640 B del riferimento. La latenza P95 della prima
preparazione a catalogo freddo si mantiene intorno a 818 ms in questa
geometria: il checkpoint privato deve misurare tutte le righe e le prove di
indice prima di riutilizzare l'extent. È una dipendenza esplicita per la
futura qualificazione incrementale e persistente di catalogo, cardinalità,
rank e copertura degli indici. Le latenze di sottomissione includono le
attese del gate di scrittura del riferimento, e il throughput completo
include la preparazione e il checkpoint.

Con COW, le richieste WAL nel testimone 1M × 30 passano da 187.231.848 a
160 byte mantenendo identica scrittura del file principale (186.974.208 B),
tail di 11.411 pagine e sequenza WMW. Nel carico bulk temporizzato, le
scritture attribuite al commit diminuiscono da 573.739.008 a 386.506.752 B
(rapporto appaiato 0,674). L'intento sigillato precedente ha mediana
576,714 ms sul commit/checkpoint, mentre l'intento metadati ha 577,346 ms.
Le due sincronizzazioni aggiuntive per il sigillo non determinano una
significativa differenza mediana a questa scala, che conserva costi di
trasferimento e di CPU rilevanti. La modalità COW resta opzionale e i
percorsi con crediti o destinazioni precedenti delegano alle alternative
ammesse. La qualifica del dispositivo fisico resta aperta.

Il consolidamento di un milione di righe per otto colonne con un gruppo
aggiornato conserva 557/557 gruppi puliti e tutte le versioni delle righe.
Le pagine aggiunte al file passano da 4.280 a 18; le scritture attribuite
da 281.620.480 a 585.728 B. Per quattro gruppi aggiornati, il tempo passa
da 299,862 a 112,658 ms, 33 pagine aggiunte e 1.671.168 B attribuiti. Il
picco RSS rimane intorno a 17,4 MiB. Il caso iniziale tiene 32 nuovi record
nella coda dopo gli UPDATE sparsi del prefisso completamente consolidato.
L'ammissione precedente era già restrittiva su prefissi misti e il probe
verifica i locator prima del cronometro per entrambe le revisioni. Le
modifiche di dimensione e ordine delle fixture durante l'integrazione
hanno corretto la selezione della geometria ammessa: la prima copia
ometteva il WAL vuoto vincolato, mentre una coda oltre la capienza del
percorso sparso consolidava nuovamente l'overlay o la demoteva. Le prove
finali conservano le copie esatte con il WAL, la verifica dei gruppi
sporchi, il confronto con un piano completo sul predecessore e ogni
cella riaperta. Nessuna osservazione dei tentativi è stata accettata.

Nelle JOIN paginabili USING su 20k × 20k si ottengono speedup appaiati
11,459× e 11,067× per delta e consolidato, con 37.646 coppie e mediana
29,400 e 30,542 ms a fronte di 28,334 ms. NATURAL ottiene 16,937 e
18,132 ms con 18.823 coppie a fronte di 20,886 ms. I picchi RSS USING
scendono da 24,141 a 23,375 MiB e da 28,109 a 27,266 MiB. I profili
minori restano misti e il percorso ON generico conserva il suo divario.
L'ordinario JOIN con aggregazione a 100k conserva un vantaggio sul
riferimento in entrambe le rappresentazioni con mediane superiori alla
revisione precedente. Le misure di ordinamento, concorrenza mista,
accesso puntuale e ampiezza restano conservate con tutte le regressioni.
La singola coppia delta da 1 GiB mostra caricamento 4,408→5,661 s e
scansione 481,637→427,000 ms; questo controllo richiede ulteriori coppie
prima di una conclusione sulla distribuzione.

## Verifica integrata e identità del sorgente

Il candidato misurato ha superato 119/119 test Release e 119/119
ASan/UBSan. Durante la prima campagna ThreadSanitizer sono passati 37/39
casi; quelli cumulativi `paged_compound_keys` e `paged_catalog_writer`
hanno raggiunto il limite di 60,05 s. Le due patch di sola registrazione
e organizzazione delle fixture separano cinque casi di JOIN residente o
paginata e quello di consolidamento incrementale, preservando gli oracoli
e i timeout. Sul sorgente finale, Release e ASan/UBSan passano ciascuno
125/125; entrambi i consumer installati passano il proprio controllo. La selezione TSan aggiuntiva passa
9/9, compresa la fixture di formato ripetuta. L'[inventario finale](tsan-final-inventory-verification.log)
dimostra il passaggio di tutti i 45 casi distinti. Tutti i target abilitati
di analisi statica passano con LLVM 23.1.7, compresi i due ricontrolli
incrementali delle fixture.

La [ricostruzione finale](final-source-reconstruction.log) dal checkpoint
e dalle tre patch verifica i 267 percorsi del manifesto finale
`dc1d8d616b7d090b6428ae5741daec515e95dc1c4ba54ff16b9148d5caf1ace0`.
Rispetto al manifesto misurato, i 206 percorsi differiscono soltanto nei
due file CMake per registrazione dei test e routing della copertura.
I 204 percorsi rimanenti, compresi sorgenti e benchmark, restano identici. Dei 159 comandi
Release, 158 corrispondono dopo normalizzazione della directory di build;
il restante cambia esclusivamente la revisione Git incorporata come
metadato del benchmark autonomo di confronto. La [verifica dei comandi](final-release-compilation-equivalence.log)
documenta la differenza. Le misurazioni utilizzano integralmente il
manifesto congelato originale.

La copertura con Apple Clang e strumenti LLVM 21 passa 125/125 test,
produce 142 profili e 49 rapporti per eseguibile. Il
[riesame delle transizioni e dei limiti residui](cow-coverage-residual-review.md)
riporta conteggi separati per funzione e istanziazione, incluse le direzioni
di ramo ancora non esercitate. L'[archivio dei rapporti](cow-coverage-reports.tar.gz)
conserva le sintesi indipendenti. Nessuna percentuale globale, MC/DC o
qualificazione degli strumenti viene attribuita a questo controllo.
I due harness di fuzzing esistenti, con LLVM 23.1.7 e ASan/UBSan, passano
10.000 esecuzioni SQL e 1.009 storage entro il limite temporale.
La [sintesi del fuzzing](cow-fuzz-summary.md) esplicita il dominio dei seed
ordinari e l'obbligo residuo di seed mirati ai nuovi protocolli.
Il gate prestazionale protetto resta inconclusivo per la build macOS
26C91 rispetto a 26B131, e la qualificazione fisica della durabilità resta
aperta.
