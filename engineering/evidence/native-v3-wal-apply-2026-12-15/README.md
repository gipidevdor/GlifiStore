# Applicazione del WAL V3 a gruppi contigui

Confronto nativo su Apple M4 arm64, macOS 27.3 (26C62), APFS interno e Apple
Clang 21. Il sorgente precedente coincide con il candidato della
[campagna sul binding V3](../native-v3-binding-reuse-2026-12-15/README.md).
I manifesti e le patch identificano i due sorgenti effettivi costruiti
dalla revisione [911bf5a](https://github.com/gipidevdor/GlifiStore/commit/911bf5a97cd1f82f45d8d5760e9c5120e424402c).

## Commit SQL e consolidamento

| Carico SQL su file | Righe × colonne | Coppie | Prima | Con scritture contigue | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: | ---: | ---: |
| Commit iniziale, delta piccolo | 1.000 × 3 | 5 | 15,02 ms | 16,90 ms | 1,064 |
| Commit iniziale, delta | 100.000 × 30 | 5 | 198,87 ms | 188,80 ms | 0,926 |
| Commit iniziale, prima del consolidamento | 100.000 × 30 | 5 | 192,66 ms | 188,49 ms | 0,978 |
| Consolidamento paginato opt-in | 100.000 × 30 | 5 | 147,07 ms | 137,69 ms | 0,926 |

La sonda SQL usa un file nuovo per processo. Controlla il digest
indipendente di tutte e sei le query, il rollback, la riapertura, il
ritiro del WAL e le dimensioni su disco. Il commit include l'intera
pubblicazione durevole. La misura del consolidamento include la sua
preparazione e la relativa pubblicazione. Nel delta 100.000 × 30 il picco
RSS del processo è 16,70 → 16,55 MiB. Le lunghezze e le allocazioni dei
file coincidono per forma.

Il commit del delta piccolo è più lento in questa serie. La fase di
riapertura nel profilo consolidato misura 2,69 → 4,81 ms, dopo
popolamento, query e rollback. Questi tempi sono osservazioni delle
fasi complete.

[Tabella SQL completa](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/wal-summary.csv) · [30 osservazioni SQL](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/wal-raw.jsonl.gz) · [Ambiente SQL](wal-environment.json)

## Controllo delle immagini preparate

| Sorgente delle immagini | Frame | Coppie | Prima | Con scritture contigue | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: | ---: | ---: |
| File di staging, coda corta | 3 | 3 | 15,05 ms | 15,09 ms | 0,943 |
| File di staging, coda contigua | 4.097 | 3 | 117,15 ms | 98,47 ms | 0,830 |
| Immagini residenti, percorso già raggruppato | 4.097 | 3 | 72,21 ms | 85,21 ms | 1,237 |

La sonda prepara la sorgente prima del cronometro e misura
`File::commit` fino al ritiro del WAL. Controlla tutti i byte del file
contro il codificatore indipendente, il WAL vuoto, il catalogo e la
riapertura. Sul caso staged da 4.097 frame il picco RSS misurato dopo
il commit è 3,81 MiB in entrambi i bracci. I rapporti delle singole coppie
vanno da 0,779 a 0,945 nel caso staged grande e da 0,762 a 1,368
nel controllo residente. Le colonne dei tempi sono mediane per
braccio. L'ultima colonna è la mediana dei rapporti delle singole coppie.

[Tabella staged completa](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/staged-summary.csv) · [18 osservazioni staged e residenti](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/staged-raw.jsonl.gz) · [Ambiente staged](staged-environment.json)

## Controllo della riapertura

| Aperture con WAL vuoto, 100.000 × 30 consolidato | Prima | Candidato | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: |
| Prima apertura per processo | 3,97 ms | 4,49 ms | 1,027 |
| Mediana delle quindici aperture successive | 153,04 µs | 164,17 µs | 1,031 |

Cinque coppie aprono lo stesso file già costruito e verificato dalla
sonda SQL. Il cronometro include solo `Database::open`. La chiusura,
la verifica di COUNT e di un'intera riga e le impronte di main e WAL
sono fuori dal timer. Le impronte coincidono per tutti i processi.
La preparazione e le letture di verifica possono scaldare la cache del
sistema operativo.

Con WAL vuoto, l'apertura verifica ancore, root e metadati e
sincronizza il sidecar e la directory padre. Nella misura isolata
i rapporti appaiati per la prima apertura vanno da 0,823 a 3,086.
La mediana appaiata è 1,027, a fronte di 1,671 per la fase completa
del benchmark SQL, che comprende anche la chiusura dell'owner.

[Tabella di riapertura](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/reopen-summary.csv) · [160 aperture](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/reopen-raw.jsonl.gz) · [Fixture e impronte](reopen-seed.json)

## Replay verificato

Il replay continua a leggere il WAL sincronizzato in finestre di quattro
frame. Ogni frame raggiunto supera i controlli di formato, checksum e
destinazione. Le immagini verificate e fisicamente adiacenti condividono
una scrittura vettoriale. Per 4.097 frame contigui il percorso senza
retry richiede 1.025 trasferimenti delle pagine dati invece di 4.097,
oltre ai passi di pubblicazione degli anchor. Le immagini sono prese in
prestito dal buffer già letto.

Se la lettura del gruppo fallisce, il replay alterna ancora lettura,
verifica e scrittura del singolo frame. Se un frame successivo è errato,
scrive il prefisso verificato prima di restituire la diagnostica.
Se la scrittura del prefisso fallisce, quell'errore ha precedenza.
I test verificano il prefisso esatto con una destinazione errata e
un'interruzione oltre la prima pagina, il WAL completo, lo stato
indeterminato del file e il recupero alla riapertura.
[Modello operativo](../../../docs/spec/models/v3-bulk-commit-transfer.md)

Il runner del profilo protetto richiede macOS 26B131 e ha rifiutato
l'ammissione del Mac aggiornato a 26C62. Il confronto appaiato usa il
sistema attuale per entrambi i bracci. [Diagnostica](protected-admission.log)

## Verifica integrata

Sono passati 89 test Release, 86 test ASan/UBSan, la prova del
pacchetto installato, l'analisi di tutti i target nativi abilitati
e Doxygen.

Il primo profilo ThreadSanitizer ha raggiunto il limite per due
test e il limite complessivo mentre l'analisi statica era in corso.
Dopo l'analisi sono passati i cinque casi rimasti senza esito, con
lo stesso preset e limite per test. Le due esecuzioni coprono tutti
i 24 test del profilo.

[Release](release.log) · [ASan/UBSan](verify-tests.log) · [Pacchetto C++](verify-consumer.log) · [Analisi](analyze-build.log) · [Documentazione](documentation.log) · [Doxygen](doxygen.log)

[Prima esecuzione ThreadSanitizer](races-initial.log) · [Limite complessivo](races-initial-profile.log.gz) · [Ripetizione](races-repeat.log) · [Copertura dei 24 casi](races-coverage.json)

## Riproduzione

I risultati originali sono conservati nel commit Git `66d028b801992ffdd960a44f2c1494009d8442ba`. [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-wal-apply-2026-12-15/SHA256SUMS)

[Comandi](wal-commands.txt) · [Sorgenti prima](prior-source-sha256.txt) · [Sorgenti candidato](candidate-source-sha256.txt) · [Impronte](SHA256SUMS)

Le osservazioni della campagna TEXT inline sono disponibili nel commit
Git `a03f246f72203c6cc6c4927af7786a3eb2045819`.
[Archivio Git della campagna TEXT](../native-v3-inline-text-2026-12-15/README.md#archivio-git)
