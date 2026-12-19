# Prime letture V3 e valutazione dello staging privato

Evidenza `GFS-EVID-NATIVE-V3-FIRST-READ-STAGING-20261219`.
Campagna Release del 19 dicembre 2026 su Apple M4 arm64, macOS 27.3
(26C62), APFS, Apple Clang build 21000503, SDK 270300 e libc++ 220106.
Le misure diagnostiche di staging si collocano fra le 01:10 e le 01:11;
le misure dei sorgenti accettati di scala e join sono state raccolte
fra le 01:22 e le 01:25 (ora locale).
Il sorgente precedente coincide con i 191 file del manifesto del candidato
accettato nella [campagna precedente](../native-v3-range-sum-reuse-2026-12-18/README.md),
SHA-256 `32e9716c781205da4a1861531b3728fd5898db95ba24790492f0e5cb776da822`.
Il commit di confronto locale `177d68d978c705d057c0f3d563cfbc12ad72f6e3`
deriva dalla revisione [66d028b](https://github.com/gipidevdor/GlifiStore/commit/66d028b801992ffdd960a44f2c1494009d8442ba)
e ricostruisce il precedente stato misurato con la patch conservata e il
relativo rapporto. Il candidato finale applica le nuove modifiche a tale stato. Il suo manifesto
SHA-256 `c5a0d1dcc00bef09204bccf883eed0fa25050f1ccf5a4852e391a0d9cac985b7`
coincide nelle campagne di scala e join. Lo staging
integrale preesistente resta il percorso del candidato finale dopo
l’esperimento diagnostico descritto separatamente.
Entrambi i bracci includono l'ammissione del percorso nativo di confronto,
qualificata nell'[audit precedente](../native-v3-range-sum-reuse-2026-12-18/current-comparison-audit.json).

## Carichi di riferimento durevoli

Cinque coppie a 1.000 righe × 3 colonne, tre a 100.000 × 30 e tre a
1.000.000 × 30, per entrambi i layout V3 e il motore SQL di riferimento.
Tutti i 55 processi previsti hanno superato le verifiche di risultato.
Ogni processo verifica le sei query, il rollback puntuale, la riapertura
ed il ritiro del WAL. Ogni misura di lettura ripetuta riassume cinque
chiamate nello stesso processo. Il commit del riferimento comprende il
checkpoint. Il picco RSS appartiene all'intero processo, dalla creazione
alla riapertura. Le tabelle riportano le mediane per profilo; i rapporti
appaiati della tabella completa hanno una propria mediana.

### 100.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT raggruppato, prima chiamata | 18,91 ms → 19,43 ms | 14,40 ms → 14,89 ms | 20,39 ms |
| COUNT raggruppato, ripetuto | 18,43 ms → 19,31 ms | 13,47 ms → 13,77 ms | 19,83 ms |
| SUM filtrato, prima chiamata | 33,98 ms → 18,62 ms | 24,91 ms → 14,29 ms | 5,33 ms |
| SUM filtrato, ripetuto | 1,79 µs → 1,71 µs | 1,83 µs → 1,79 µs | 5,25 ms |
| Ricerca puntuale, prima chiamata | 97,29 µs → 86,04 µs | 376,25 µs → 394,79 µs | 52,58 µs |
| Ricerca puntuale, ripetuta | 35,96 µs → 2,29 µs | 232,25 µs → 2,12 µs | 22,71 µs |
| Finestra ordinata di 128 righe, prima chiamata | 16,29 ms → 16,72 ms | 35,87 ms → 26,78 ms | 167,67 µs |
| Finestra ordinata, ripetuta | 34,58 µs → 33,04 µs | 35,00 µs → 32,62 µs | 140,75 µs |
| Self-join su 16 chiavi, prima chiamata | 127,54 µs → 136,92 µs | 126,62 µs → 138,62 µs | 39,83 µs |
| Self-join, ripetuto | 40,12 µs → 41,67 µs | 42,92 µs → 40,88 µs | 17,00 µs |
| BEGIN, UPDATE puntuale e rollback | 96,25 µs → 57,67 µs | 327,96 µs → 49,46 µs | 24,88 µs |
| Commit e checkpoint | 202,45 ms → 199,36 ms | 199,13 ms → 197,29 ms | 36,12 ms |
| Chiusura e riapertura | 4,41 ms → 5,59 ms | 4,46 ms → 4,39 ms | 971,08 µs |
| Picco RSS | 16,38 MiB → 16,41 MiB | 19,30 MiB → 19,75 MiB | 11,56 MiB |
| Dimensione logica del file | 35,67 MiB → 35,67 MiB | 74,72 MiB → 74,72 MiB | 8,97 MiB |

A 100.000 righe la prima SUM si riduce del 45,2% in delta e del 44,5%
in consolidato in mediana appaiata. La prima finestra consolidata scende
da 35,87 a 26,78 ms (−24,1%); in delta varia da 16,29 a 16,72 ms.
Le ricerche puntuali ripetute richiedono 2,29 e 2,12 µs, rispetto ai
22,71 µs del riferimento. Il rollback puntuale scende del 40,8% e
83,8% in mediana appaiata. Il picco RSS cresce dello 0,1% e 2,1%.
La riapertura delta cresce del 51,3% in mediana appaiata; i tre rapporti
misurano una variazione del profilo completo di questa fixture. Il
commit si mantiene intorno a 200 ms, rispetto ai 36,12 ms del riferimento.

### 1.000.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT raggruppato, prima chiamata | 206,78 ms → 206,77 ms | 146,76 ms → 154,77 ms | 225,61 ms |
| COUNT raggruppato, ripetuto | 205,77 ms → 206,29 ms | 151,24 ms → 154,86 ms | 210,11 ms |
| SUM filtrato, prima chiamata | 362,61 ms → 178,84 ms | 269,13 ms → 142,28 ms | 60,08 ms |
| SUM filtrato, ripetuto | 1,71 µs → 1,62 µs | 1,67 µs → 1,71 µs | 58,99 ms |
| Ricerca puntuale, prima chiamata | 124,50 µs → 108,25 µs | 435,25 µs → 470,67 µs | 88,50 µs |
| Ricerca puntuale, ripetuta | 49,33 µs → 2,21 µs | 242,38 µs → 2,21 µs | 22,58 µs |
| Finestra ordinata di 128 righe, prima chiamata | 175,55 ms → 178,81 ms | 374,15 ms → 279,29 ms | 169,00 µs |
| Finestra ordinata, ripetuta | 35,29 µs → 35,46 µs | 35,04 µs → 35,17 µs | 136,62 µs |
| Self-join su 16 chiavi, prima chiamata | 145,00 µs → 143,17 µs | 137,46 µs → 141,62 µs | 39,33 µs |
| Self-join, ripetuto | 41,21 µs → 44,21 µs | 39,46 µs → 45,83 µs | 16,79 µs |
| BEGIN, UPDATE puntuale e rollback | 121,67 µs → 55,33 µs | 374,46 µs → 56,42 µs | 24,71 µs |
| Commit e checkpoint | 1,80 s → 1,80 s | 1,80 s → 1,81 s | 116,85 ms |
| Chiusura e riapertura | 4,66 ms → 2,15 ms | 3,06 ms → 5,21 ms | 994,83 µs |
| Picco RSS | 16,48 MiB → 16,55 MiB | 19,28 MiB → 19,39 MiB | 11,78 MiB |
| Dimensione logica del file | 354,98 MiB → 354,98 MiB | 743,92 MiB → 743,92 MiB | 89,72 MiB |

A un milione di righe la prima SUM filtrata scende da 362,61 a 178,84 ms
in delta e da 269,13 a 142,28 ms in consolidato (−48,2% e −47,1% in
mediana appaiata). Il riferimento misura 60,08 ms. La prima finestra
consolidata scende da 374,15 a 279,29 ms (−24,7% in mediana appaiata),
mentre la prima finestra delta rimane attorno a 179 ms. Il punto ripetuto
richiede circa 2,21 µs in entrambi i layout, dieci volte più veloce del
riferimento in mediana appaiata. BEGIN, UPDATE puntuale e rollback si
riducono a 55,33 e 56,42 µs rispetto a 24,71 µs del riferimento.

Nel layout consolidato si osservano anche una riapertura di 3,06 → 5,21 ms
(rapporto appaiato 1,70), una prima ricerca puntuale con rapporto 1,084 e
un join ripetuto con rapporto 1,179. Nel delta la riapertura scende da
4,66 a 2,15 ms e il join ripetuto cresce del 7,3% in mediana appaiata.
Le misure comprendono la variabilità del processo e delle condizioni
native nelle tre coppie. Il picco RSS varia di +0,5% e +0,2% in mediana
appaiata. Il commit resta intorno a 1,8 s contro 116,85 ms del riferimento,
con rapporti 1,011 e 1,007. Le estensioni logiche dei file V3 coincidono
fra i bracci. Le misure di prima finestra, prima somma, commit e
residenza definiscono ancora divari verso il riferimento.

Il controllo da 1.000 × 3 mostra una prima SUM di 273,71 → 161,92 µs
in delta e 388,83 → 230,04 µs dopo consolidamento. Le ricerche puntuali
ripetute scendono da 38,92 a 1,42 µs e da 72,33 a 1,29 µs, contro i
5,12 µs del riferimento. Il picco RSS è 8,25 → 8,33 MiB e 8,77 → 8,81 MiB.
La prima finestra delta cresce del 9,9% e il commit delta del 7,0% in
mediana appaiata. Le altre variazioni per il carico breve sono nella
tabella completa.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/scale-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/scale-raw.jsonl.gz) ·
[Ambiente](scale-environment.json)

### Primo SUM, prima finestra e ricerca puntuale

La prima somma BIGINT filtrata su una proiezione diretta compatta può
accumulare il risultato durante il passaggio ordinario di membership.
Si ammette il risultato quando ogni prefisso aritmetico ordinato è valido,
lo stesso proprietario immutabile è mantenuto e il limite delle pagine
copre conservativamente il replay. Al confine ordinario del fold si
addebitano i passi logici e si verificano le parole di membership nello
stesso ordine. Un overflow speculativo, una forma esclusa o un limite
insufficiente conservano il replay ordinario con la diagnostica e
l'ordine di errore originali. Le letture ripetute possono usare il
risultato completato già ammesso sul medesimo epoch.

Nella prima finestra su un segmento consolidato, le viste dei blocchi
mantengono le verifiche di struttura, valori, limiti e ordine dei blocchi
raggiunti. Per le colonne BIGINT non nullable ammesse si può ricostruire
soltanto la chiave delle righe escluse e tutte le colonne richieste delle
righe selezionate. Il testimone rimane nel cache limitato delle pagine raw,
vincolato alle viste e alle coordinate che ha verificato. I percorsi di
lettura ordinari conservano il dominio e i controlli quando la forma non
rientra in tale ammissione.

La ricerca indicizzata BIGINT può trattenere una sola riga positiva per
binding nativo registrato, per schemi di al massimo 32 colonne BIGINT
non nullable. Si riusano le celle, la posizione e la carica delle richieste
alle pagine per la stessa chiave, epoch e tabella, dopo le ammissioni di
salute, metadati e limiti. L'UPDATE puntuale può riusare quel testimone
mantenendo i suoi controlli sulle coordinate, la preparazione privata, i
limiti e gli addebiti del predicato. Gli output possiedono le proprie celle.

## Prima esecuzione del join con e senza finestra di copertura

Il runner isolato prepara, con l'eseguibile Release precedente, un file
V3 di 100.000 × 30 per layout. I bracci leggono gli stessi byte del file
e del WAL vuoto, con impronte prima e dopo ciascuna osservazione. Ogni
nuovo processo apre il database ed esegue il primo join immediato oppure
lo precede con la finestra `SELECT *` ordinata di 128 righe che copre le
16 chiavi del join. Il cronometro del join include solo il normale
`read_workload` della query. Apertura e finestra facoltativa hanno misure
distinte. L'oracolo verifica ogni cella e l'impronta indipendente Python.
La cache del filesystem può essere calda per le comuni verifiche delle
impronte. Il picco RSS include apertura, eventuale finestra e join.

| Layout | Stato iniziale del join | Prima | Candidato | Rapporto mediano appaiato |
| --- | --- | ---: | ---: | ---: |
| Delta | Senza finestra | 42,85 ms | 17,58 ms | 0,4103 |
| Delta | Dopo finestra | 151,62 µs | 165,25 µs | 1,0789 |
| Consolidato | Senza finestra | 34,41 ms | 34,40 ms | 0,9910 |
| Consolidato | Dopo finestra | 161,71 µs | 171,38 µs | 1,0561 |

Il nuovo percorso del primo operando di un intervallo indipendente, con
chiave BIGINT monotona e sole righe inline, può conservare tutte le celle
delle righe selezionate. L'intervallo ammette al massimo 128 chiavi, 256
colonne e 64 KiB di valori. Una seconda proiezione coperta nello stesso
intervallo, sullo stesso proprietario ed epoch, trova le celle già
verificate e conserva gli addebiti dell'operatore ordinario. La lettura
consolidata segue i propri controlli delle colonne effettivamente richieste.
Il profilo di scala esegue il join dopo la finestra ordinata e può beneficiare
del testimone di copertura già qualificato nella campagna precedente.

Il nuovo primo join isolato senza finestra scende in delta da 42,85 a
17,58 ms (rapporto appaiato mediano 0,410; intervallo 0,383–0,437).
Il caso consolidato conserva la propria lettura ordinaria delle colonne
richieste e misura 34,41 → 34,40 ms (rapporto appaiato 0,991). Dopo la
finestra entrambi restano nell'ordine di 0,16–0,17 ms. Il tempo della
finestra preparatoria si misura a parte; il candidato impiega 17,55 ms
in delta e 27,81 ms in consolidato, rispetto a 17,35 e 37,96 ms prima.
I 24 processi hanno verificato esattamente il join a 16 righe
(impronta `3237253defecbcc5`), la finestra di 128 righe e 30 colonne
quando richiesta (impronta `f44e586a95a2f71d`) e gli stessi file e WAL
vuoti prima e dopo ciascun processo.

[Tabella join](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/join-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/join-raw.jsonl.gz) ·
[Ambiente](join-environment.json)

## Esperimento diagnostico scartato: staging con blocchi zero omessi

La variante sperimentale ha mantenuto gli esiti logici e i byte canonici,
ma le misure native hanno determinato il rigetto della modifica allo
staging. Tutte le 56 osservazioni sono state completate con gli oracoli
previsti. Il sorgente della variante è distinto dal candidato finale;
il suo manifesto SHA-256 è
`363f463b77560b5b90fa3c364fc9c6c2357c3da4f982e9cbff44c9d47ed5894d`.
La patch completa della variante e il suo manifesto identificano
l'esperimento riproducibile. Le seguenti tabelle hanno valore diagnostico.
Il candidato finale adotta lo staging integrale del baseline.

Sette coppie per forma. Il caso con payload corto usa esattamente il
codificatore indipendente della precedente campagna; il controllo denso
adopera immagini con payload interamente presente, salvo le pagine di
catalogo e RootSet. Si confrontano 3 e 4.097 frame di staging a payload
corto, 4.097 frame di staging densi e 4.097 immagini residenti con
payload corto. Per ogni osservazione il runner verifica gli esatti byte
persistiti, la riapertura di radice e catalogo e il ritiro del WAL. Le
misure di append sommano gli intervalli delle singole append sincrone
con la codifica indipendente fuori dal loro cronometro; la preparazione
completa include anche la costruzione delle immagini e la creazione del
proprietario. Nel controllo residente l'intervallo di append misura il
trasferimento nella riserva di immagini. Il commit parte dopo entrambe
le misure e comprende il ritiro del WAL, come nella campagna precedente.

| Immagini | Frame | Append baseline → esperimento | Preparazione completa baseline → esperimento | Commit baseline → esperimento | Rapporti appaiati append / commit |
| --- | ---: | ---: | ---: | ---: | ---: |
| Staging, payload corto | 3 | 40,13 µs → 49,63 µs | 744,75 µs → 837,83 µs | 15,18 ms → 16,13 ms | 1,428 / 1,048 |
| Staging, payload corto | 4.097 | 51,05 ms → 59,22 ms | 533,29 ms → 541,47 ms | 112,19 ms → 110,85 ms | 1,122 / 0,996 |
| Staging, payload denso | 4.097 | 49,99 ms → 53,54 ms | 542,97 ms → 543,40 ms | 109,30 ms → 108,72 ms | 1,119 / 1,002 |
| Residenti, payload corto | 4.097 | 10,21 ms → 10,84 ms | 491,72 ms → 492,31 ms | 76,28 ms → 75,42 ms | 1,036 / 0,986 |

| Immagini | Frame | Extent scratch baseline → esperimento | Allocazione scratch baseline → esperimento | RSS picco preparazione baseline → esperimento | RSS picco commit baseline → esperimento |
| --- | ---: | ---: | ---: | ---: | ---: |
| Staging, payload corto | 3 | 48,00 KiB → 36,00 KiB | 48,00 KiB → 12,00 KiB | 4,05 MiB → 4,03 MiB | 4,12 MiB → 4,11 MiB |
| Staging, payload corto | 4.097 | 64,02 MiB → 64,00 MiB | 64,02 MiB → 63,27 MiB | 4,05 MiB → 4,03 MiB | 4,19 MiB → 4,17 MiB |
| Staging, payload denso | 4.097 | 64,02 MiB → 64,00 MiB | 64,02 MiB → 64,00 MiB | 4,05 MiB → 4,03 MiB | 4,19 MiB → 4,17 MiB |
| Residenti, payload corto | 4.097 | — | — | 68,06 MiB → 68,05 MiB | 68,08 MiB → 68,06 MiB |

Il trasporto scratch sperimentale ometteva soltanto i blocchi finali interamente
zero di 4 KiB verificati sui byte effettivi. Conservava la stessa posizione
e il limite logico per pagina; in caso di append incompleta, il retry
riscriveva l'intera pagina. La lettura verificava il trasferimento fisico
delle parti materializzate prima di ricostruire la coda intenzionalmente
omessa. La variante preservava byte canonici, sincronizzazione e recupero
del WAL. Le estensioni dei file durevoli coincidevano in tutte le prove.

Il runner osserva l'inode scratch privato identificando il solo nuovo
file descriptor del processo, verificando proprietario, tipo regolare e
assenza di link. Legge `st_size` e `st_blocks × 512` con `fstat`, dopo la
preparazione e prima del commit, senza sincronizzarlo. Questa allocazione
è quella segnalata dal filesystem in quel momento. `TMPDIR` appartiene
alla directory temporanea di ogni prova sul medesimo volume. L'RSS è il
picco dell'intero processo al confine indicato; la misura include anche
la preparazione già completata. Il controllo residente non apre inode di
staging.

La coda da 4.097 frame con payload corto riduce l'allocazione scratch
segnalata da APFS da 67.125.248 a 66.338.816 byte (−1,17%), mentre
l'append cresce del 12,23% in mediana appaiata (rapporti 1,054–1,241).
La preparazione completa e il commit insieme crescono dello 0,98%.
Nel controllo denso l'append cresce dell'11,94% (0,831–1,218), con
un risparmio di allocazione di 12.288 byte. Tre frame riducono
l'allocazione da 49.152 a 12.288 byte (−75%), ma l'append aumenta del
42,80% in mediana appaiata (0,981–4,156) e preparazione più commit del
5,19%. Il controllo residente misura un rapporto mediano appaiato di
1,036 per l'append e 0,986 per il commit. Il risparmio di allocazione
nei casi grandi risulta insufficiente rispetto all'aumento osservato
del costo di append. La modifica viene quindi rimossa
prima della nuova qualificazione del candidato finale.

[Tabella diagnostica](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/staging-rejection-summary.csv) ·
[Osservazioni diagnostiche](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/staging-rejection-raw.jsonl.gz) ·
[Ambiente diagnostico](staging-rejection-environment.json) ·
[Manifesto della variante](staging-rejection-candidate-source-sha256.txt) ·
[Patch della variante](staging-rejection-candidate-source.patch.gz)

## Qualificazione e riproduzione

Il profilo prestazionale protetto esige macOS 26B131; la configurazione
corrente 26C62 produce il verdetto inconclusivo per ambiente incompatibile.
Il baseline, i casi e i limiti del contratto rimangono fissati alle
condizioni prescritte. Le osservazioni locali accoppiano i due sorgenti
sullo stesso host e sugli stessi confini di misura descritti sopra.

[Ammissione prestazionale](protected-admission.log) · [Comandi](commands.txt)

La prima configurazione di verifica ha superato 89 test Release e 86
ASan/UBSan. Durante ThreadSanitizer il caso combinato `paged_execution`
ha raggiunto il limite per test a 60,04 secondi, dopo l'aggiunta del caso
SUM con 75.000 righe e spill della membership. Il caso aggiunto viene
eseguito invariato in un gruppo dedicato `paged_filtered_sum`, con
l'opzione `--paged-filtered-sum`. Mantiene le etichette CTest `quick`,
`concurrency`, `storage` e il limite ordinario di 60 secondi per caso.
La suddivisione separa gli intervalli di verifica degli stessi percorsi.

La configurazione definitiva, con staging integrale e i test separati,
supera tutti i 90 test Release, gli 87 ASan/UBSan e i 25 ThreadSanitizer.
I casi ThreadSanitizer separati `paged_execution` e `paged_filtered_sum`
passano rispettivamente in 53,34 e 57,32 s. L'analisi statica completa,
le ricompilazioni incrementali e l'analisi del sorgente accettato hanno
esito positivo. Passano entrambi i consumer installati finali.

[ThreadSanitizer iniziale](tsan-tests.log) ·
[Release accettato](release-accepted-tests.log) ·
[ASan/UBSan accettato](sanitizers-accepted-tests.log) ·
[ThreadSanitizer accettato](tsan-accepted-tests.log) ·
[Analisi statica completa](analyze-stable-build.log.gz) ·
[Analisi delle modifiche](analyze-build.log.gz) ·
[Analisi della variante](analyze-final-build.log.gz) ·
[Analisi del sorgente accettato](analyze-accepted-build.log.gz) ·
[Consumer Release](release-accepted-consumer.log) ·
[Consumer ASan/UBSan](sanitizers-accepted-consumer.log)

Passano i controlli finali di formattazione, documentazione e workflow,
oltre alla generazione del sito con l'API Doxygen.
[Formato](format.log) · [Documentazione](documentation.log) ·
[Workflow](workflows.log) · [Doxygen](doxygen.log)

[Manifesto precedente](prior-source-sha256.txt) ·
[Manifesto candidato](candidate-source-sha256.txt) ·
[Patch candidato](candidate-source.patch.gz) ·
[Snapshot precedente](prior-snapshot-commit.txt) ·
[Ricostruzione precedente](prior-worktree.patch.gz) ·
[Fixture join](stock-fixture.inc.gz) ·
[Fixture diagnostica](staging-rejection-wire-fixture.inc.gz) ·
[Integrità dei file](SHA256SUMS)

## Archivio Git

Le sei tabelle e osservazioni originali sono conservate nel commit Git `70a9d31de9a945d93e26648dca1698bfc77766c9`. Il riferimento locale `codex/benchmark-archive-v3-first-read-staging-20261219` conserva il commit fino alla pubblicazione remota. I collegamenti immutabili saranno disponibili sul remoto dopo tale pubblicazione. [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/70a9d31de9a945d93e26648dca1698bfc77766c9/engineering/evidence/native-v3-first-read-staging-2026-12-19/SHA256SUMS).
