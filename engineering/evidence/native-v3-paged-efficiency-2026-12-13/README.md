# Efficienza dei percorsi V3 paginati

Release nativa su Apple M4 arm64, macOS 27.2.1, APFS interno e Apple Clang 21.
Il confronto primario usa la revisione [`1b75825`](https://github.com/gipidevdor/GlifiStore/commit/1b75825e7243ea8493a4c88719c7b9432eba7581) e il candidato identificato dal manifesto dei sorgenti e dalla patch.
Ogni processo della matrice crea un file nuovo. Le repliche di scala alternano l'ordine delle due revisioni.
Il motore SQL di riferimento usa WAL con sincronizzazione piena e checkpoint esplicito.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/raw.jsonl.gz) · [UPDATE puntuali](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/point.jsonl.gz) · [Ambiente](environment.json) · [Impronte del primo candidato](STAGE_ONE_SOURCE_SHA256SUMS)

## 1.000.000 righe × 30 colonne su disco

Mediane di tre processi per profilo. Le letture ripetute riassumono cinque chiamate per processo.
Le misure sono della prima integrazione e includono scansione tipizzata, riuso della finestra,
staging sparso, aggregazioni e trasferimenti WAL a finestre.

| Operazione | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Intervallo ordinato di 128 righe, prima chiamata | 678,39 → 181,14 ms | 749,72 → 409,52 ms | 0,172 ms |
| Stesso intervallo, chiamate successive | 676,15 → 0,061 ms | 755,36 → 0,062 ms | 0,136 ms |
| SUM filtrato, chiamate successive | 1.372,05 → 455,24 ms | 322,34 → 306,32 ms | 61,14 ms |
| COUNT per gruppo, chiamate successive | 854,20 → 245,17 ms | 325,01 → 176,95 ms | 224,95 ms |
| BEGIN, UPDATE puntuale e rollback | 1.773,32 → 0,184 ms | 1.922,18 → 0,446 ms | 0,021 ms |
| Commit fino al ritiro del WAL | 1.983,61 → 2.007,78 ms | 1.886,94 → 1.841,87 ms | 138,78 ms |
| Picco RSS | 16,33 → 16,34 MiB | 19,16 → 19,36 MiB | 11,73 MiB |

Il tempo del riferimento per lo stesso confine di commit si ricava sommando COMMIT e checkpoint nella singola replica.
I tempi sui due layout nativi collocano il ritiro del WAL dentro COMMIT.
La dimensione logica del file è stabile per ciascuna forma e layout.

La finestra riusata è legata a file, epoch, tabella e input SQL verificato.
Una prima esecuzione legge e controlla ancora le pagine raggiunte. Le chiamate successive
leggono i metadati e ricostruiscono un risultato indipendente.
La preparazione puntuale usa una singola riga quando il checkpoint ha già verificato
il dominio denso degli identificativi. Un'altra istruzione che richiede la tabella completa
può attivare la ricostruzione paginata.

## UPDATE puntuale commesso

Transazione, preparazione e commit fino al ritiro del WAL insieme. Mediane di cinque campioni.
La sonda puntuale esegue i due motori nello stesso processo e verifica tutte le righe
dopo la riapertura. Le misure puntuali riguardano il tempo per campione.

| Forma | V3 prima → dopo | Riferimento nella serie dopo |
| --- | ---: | ---: |
| 10.000 × 2 | 22,10 → 8,48 ms | 3,75 ms |
| 100.000 × 2 | 72,66 → 8,60 ms | 3,66 ms |

A 100.000 righe la fase BEGIN e UPDATE passa da 64,27 a 0,23 ms.
Il tempo restante è concentrato nella pubblicazione durevole.

## Seconda integrazione su Apple Silicon

La proiezione inline controlla tutti i tag e decodifica solo le celle richieste.
Il kernel NEON tratta otto tag per volta, con coda scalare e decodifica ordinaria
in caso di rifiuto. Il conteggio semplice riusa la cardinalità della directory
dopo una verifica riuscita sotto lo stesso epoch.

| Forma e misura | Primo candidato | Sorgenti finali |
| --- | ---: | ---: |
| Delta 1.000.000 × 30, COUNT ripetuto | 65,19 ms | 25,79 µs |
| Delta 1.000.000 × 30, SUM filtrato ripetuto | 448,70 ms | 430,80 ms |
| Delta 1.000.000 × 30, COUNT per gruppo ripetuto | 246,44 ms | 233,52 ms |
| Delta 10.000 × 10, SUM filtrato ripetuto | 2,78 ms | 2,89 ms |
| Consolidamento opt-in 100.000 × 30 | 1.818,60 ms | 180,19 ms |
| Consolidamento opt-in 1.000.000 × 30 | 25,79 s | 1,51 s |
| BEGIN, UPDATE e rollback dopo consolidamento opt-in 1.000.000 × 30 | 24,49 s | 428,21 µs |

Il consolidamento opt-in riusa la prova del catalogo per evitare la seconda
verifica completa e legge le celle selezionate in un buffer tipizzato. Dopo
una pubblicazione riuscita mantiene quella prova quando appartiene
all'anchor immediatamente precedente. Sulla fixture da un milione di righe
la lunghezza logica del file opt-in resta 724,66 MiB.

Nel controllo sullo stesso sorgente finale, il consolidamento da 100.000
righe passa da 183,26 ms con un partecipante a 173,32 ms in modalità
automatica. Al milione passa da 1.554,43 a 1.540,22 ms, con picco RSS da 17,56
a 18,81 MiB. Il writer prepara le colonne indipendenti in parallelo e
consuma risultati e diagnostiche nell'ordine canonico. Il vantaggio maggiore
viene dal lavoro evitato nel catalogo. Il consolidamento a pagine resta
opt-in.

Tutti i 48 processi di questa serie passano gli stessi oracoli esatti.
La verifica Release iniziale confronta l'intero file prodotto da strategia
ordinaria, preparazione tipizzata seriale e quattro partecipanti. La suite
corrente confronta i file completi su una fixture ridotta e tutte le pagine
canoniche di quattro gruppi più la coda scalare con uno e quattro
partecipanti. Le due verifiche conservano la copertura con meno I/O nelle
build strumentate. [Matrice della seconda integrazione](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/followup.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/followup.jsonl.gz) · [Sorgenti finali](SOURCE_SHA256SUMS)

## Perimetro e correttezza

La matrice copre 1.000, 100.000 e 1.000.000 di righe a 30 colonne. Tutti i 39 processi
controllano conteggio, digest e ordine dei risultati delle sei query, rollback e riapertura.
I primi test Release coprono il riuso per epoch, la corruzione oltre la finestra, gli identificativi
fuori ordine, i limiti di lavoro, NULL, overflow, un errore in un campo non proiettato
e il vincolo tra frame WAL e indirizzo fisico ammesso. [Prove Release della prima integrazione](stage-one-release-tests.log)

La prima chiamata segue una preparazione controllata del file. La misura di riapertura
mantiene la cache del sistema operativo. Le osservazioni coprono una tabella BIGINT e un
processo alla volta sul Mac provato.

## Carichi storici protetti

L'intero profilo fissato ha eseguito 196 osservazioni appaiate con gli oracoli
originari. La sonda RSS compila usando il validatore logico attuale anche
contro la revisione storica fissata. Fixture misurate, soglie e riferimento
`6b1420cd3731fa40292ab30163103155dc92fd9e` conservano i valori del contratto.

Il primo candidato ha superato **7 criteri su 15**. I criteri oltre soglia
comprendono lookup e intervalli TEXT su file, inserimenti TEXT su file e
latenza del conteggio BIGINT misto in memoria. Sulla chiave TEXT singola,
la mediana di un lookup mancante è 416 ns nel riferimento storico e
16,24 ms sul candidato. Il caso esegue un controllo di assenza sulla
directory V3 quando la ricerca nell'indice manca. I vantaggi misurati sui
carichi BIGINT del confronto principale hanno un perimetro distinto.

[Decisioni del profilo](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/protected-qualification.json) · [Mediane](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/protected-summary-7.csv) · [Controllo a 21 coppie](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/protected-summary-21.csv) · [Provenienza](protected-provenance.json)

[Coppie del profilo](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/protected-paired-7.jsonl) · [Coppie del controllo](https://github.com/gipidevdor/GlifiStore/blob/911bf5a97cd1f82f45d8d5760e9c5120e424402c/engineering/evidence/native-v3-paged-efficiency-2026-12-13/protected-paired-21.jsonl)

## Verifica finale

Sono passati 89 test Release sul codice di produzione, 86 test con
AddressSanitizer e UndefinedBehaviorSanitizer e 24 test con ThreadSanitizer.
Sono passate la verifica del pacchetto installato, l'analisi statica di tutti
i target nativi abilitati, la formattazione e la generazione Doxygen.

Il primo giro ASan/UBSan ha raggiunto il timeout nel test del catalog writer.
La separazione delle prove su file e in memoria riduce il test corretto a
15,65 s nello stesso profilo e conserva il limite di tempo.

[Release](release-tests.log) · [ASan/UBSan](verify-tests.log) · [Timeout iniziale](verify-initial-tests.log) · [ThreadSanitizer](races-tests.log) · [Pacchetto C++](verify-consumer.log) · [Analisi](analyze-build.log) · [Doxygen](doxygen.log)

[Riproduzione](commands.txt) · [Impronte](SHA256SUMS)
