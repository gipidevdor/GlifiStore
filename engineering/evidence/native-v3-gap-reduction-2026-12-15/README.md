# Riduzione dei divari V3 sul motore SQL di riferimento

Campagna nativa Release su Apple M4 arm64, macOS 27.3 (26C62), APFS interno,
Apple Clang 21 build 21000401 e libc++ 220106. Entrambi i bracci usano
l’SDK 27.3 e provengono da
[2dd8776](https://github.com/gipidevdor/GlifiStore/commit/2dd877604c8597da49c722e807d9bca5462ec669).
I manifesti identificano i sorgenti compilati e la patch ricostruisce il
candidato.

## Confronto appaiato a 100.000 righe × 30 colonne

Tre coppie per layout durevole, con un processo di riferimento per coppia.
Ogni processo verifica sei query, il rollback dell’aggiornamento puntuale,
la riapertura e il ritiro del WAL. La tabella riporta le mediane per profilo.
Le letture ripetute riassumono cinque chiamate per processo. I rapporti
appaiati nella tabella completa hanno una propria mediana.

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT per gruppo, ripetuto | 1.311,92 → 17,40 ms | 1.378,47 → 13,48 ms | 20,24 ms |
| SUM filtrato, ripetuto | 37,32 → 31,72 ms | 29,00 → 24,00 ms | 5,59 ms |
| Finestra ordinata di 128 righe, prima chiamata | 15,88 → 15,23 ms | 41,81 → 35,24 ms | 0,162 ms |
| Stessa finestra, ripetuta | 35,42 → 33,58 µs | 35,79 → 32,50 µs | 133,46 µs |
| BEGIN, UPDATE puntuale e rollback | 134,42 → 110,04 µs | 354,29 → 338,25 µs | 18,88 µs |
| Commit e checkpoint | 177,65 → 194,18 ms | 190,00 → 173,80 ms | 34,11 ms |
| Picco RSS, intero processo | 17,22 → 16,34 MiB | 20,02 → 19,31 MiB | 11,58 MiB |

Il COUNT per gruppo sfrutta il percorso scalare a pagine ora ammesso per
SDK 27.3. Il SUM e gli altri aggregati ammessi riusano lo spazio della riga
proiettata durante scansione e replay. La finestra consolidata può escludere
le righe attraverso la sola chiave quando il blocco corrente è già verificato.
Il primo UPDATE sparso riusa i metadati già vincolati all’epoch della
transazione e addebita le richieste di metadati saltate prima del probe.

Il controllo da 1.000 × 3, con cinque coppie per layout, conserva la
misura di avvio e dei carichi piccoli. Il COUNT per gruppo ripetuto scende
da 311 a 205 µs in delta e da 331 a 236 µs dopo consolidamento. Il
riferimento misura 130 µs. A 100.000 righe il commit delta resta
variabile e la sua mediana appaiata cresce del 9,1% in questa serie.
[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-gap-reduction-2026-12-15/scale-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-gap-reduction-2026-12-15/scale-raw.jsonl.gz) · [Ambiente](scale-environment.json)

## Scala a 1.000.000 righe × 30 colonne

Tre processi per layout del candidato e del riferimento, sullo stesso
carico durevole. Queste misure determinano la scala e i divari residui
per lo stesso output SQL. Il confronto appaiato con il sorgente precedente
si ferma a 100.000 righe. La prima chiamata segue la preparazione del
file e può beneficiare della cache del sistema operativo.

| Misura | V3 delta | V3 consolidato | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT per gruppo, ripetuto | 187,32 ms | 148,10 ms | 220,19 ms |
| SUM filtrato, ripetuto | 314,37 ms | 276,51 ms | 59,71 ms |
| Finestra ordinata di 128 righe, prima chiamata | 152,89 ms | 379,61 ms | 0,174 ms |
| Stessa finestra, ripetuta | 32,00 µs | 30,67 µs | 140,83 µs |
| Self-join su 16 chiavi, prima chiamata | 385,77 ms | 325,42 ms | 37,08 µs |
| BEGIN, UPDATE puntuale e rollback | 121,71 µs | 347,71 µs | 19,79 µs |
| Commit e checkpoint | 1,71 s | 2,05 s | 127,66 ms |
| Chiusura e riapertura | 3,79 ms | 2,22 ms | 0,89 ms |
| Picco RSS, intero processo | 16,50 MiB | 19,50 MiB | 12,05 MiB |
| Dimensione logica del file dati | 354,98 MiB | 743,92 MiB | 89,72 MiB |

Il raggruppamento e la finestra ripetuta precedono il riferimento su questa
fixture. I divari maggiori restano nella prima finestra, nel primo join e
nel commit durevole. La misura del riferimento somma COMMIT e checkpoint
nella singola osservazione. L’effettiva durabilità sui diversi dispositivi
resta una verifica separata.

## Commit con immagini WAL preparate

Sette coppie per forma. Il cronometro include il commit e il ritiro del WAL.
Il checksum del footer riusa il CRC già verificato del frame e i byte
persistiti sono confrontati con un codificatore indipendente. Per 4.097
frame si evita una lettura dei dati per frame, pari a circa 64 MiB di
payload complessivo. I punti di sincronizzazione e l’ordine di pubblicazione
seguono lo stesso contratto.

| Immagini | Frame | Prima | Candidato | Rapporto mediano appaiato |
| --- | ---: | ---: | ---: | ---: |
| Staging, coda corta | 3 | 6,70 ms | 6,65 ms | 0,823 |
| Staging, coda contigua | 4.097 | 98,60 ms | 91,20 ms | 0,895 |
| Residenti, coda contigua | 4.097 | 80,00 ms | 73,69 ms | 0,940 |

Nel caso staged grande i rapporti delle singole coppie vanno da 0,708 a
1,048 e il picco RSS passa da 3,84 a 3,88 MiB. Le estensioni dei file
coincidono per ogni forma.
[Tabella staged](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-gap-reduction-2026-12-15/staged-summary.csv) · [Osservazioni staged](https://github.com/gipidevdor/GlifiStore/blob/66d028b801992ffdd960a44f2c1494009d8442ba/engineering/evidence/native-v3-gap-reduction-2026-12-15/staged-raw.jsonl.gz) · [Ambiente staged](staged-environment.json)

## Qualificazione e riproduzione

L’audit SDK confronta le SHA-256 di 903 header libc++ raggiunti dal
compilatore e nove implementazioni preprocessate di ordinamento e
membership fra SDK 27.2 e SDK 27.3. Le impronte coincidono. La sonda
conferma l’ammissione del percorso nativo sull’SDK effettivamente usato.
La suite Release esercita equivalenza dell’ordine, addebiti, limiti,
diagnostiche, ritorno ordinario e WAL con guasti controllati.

Passano 89 test Release, 86 ASan/UBSan e 24 ThreadSanitizer, l’analisi
statica di tutti i target abilitati, i consumer installati e Doxygen.
Le prime esecuzioni concorrenti raggiungono il limite di tempo in un caso
ASan/UBSan e tre casi ThreadSanitizer. Le esecuzioni isolate verificano
tutti i casi rimasti. Per il solo test combinato `engine` sotto
ThreadSanitizer, il limite passa da 60 a 120 secondi dopo due scadenze
osservate. Il test supera l’ultima esecuzione in 54,75 secondi.
L’eseguibile di misura, le quattro librerie Release e i comandi
del compilatore mantengono le impronte della campagna.

[Release](release-tests.log) · [Pacchetto Release](release-consumer.log) ·
[ASan/UBSan iniziale](verify-initial.log) · [Ripetizione ASan/UBSan](verify-repeat.log) ·
[Pacchetto ASan/UBSan](verify-consumer.log) ·
[ThreadSanitizer iniziale](races-initial.log) · [Ripetizione ThreadSanitizer](races-repeat.log) ·
[Test combinato](races-engine.log) · [Copertura](verification-coverage.json) ·
[Analisi statica](analyze-build.log.gz) · [Doxygen](doxygen.log)

Il profilo prestazionale protetto esige macOS 26B131 e ha rifiutato
l’host 26C62. Le osservazioni sopra confrontano i bracci sullo stesso host
aggiornato, con i propri confini di misura.
[Audit](sdk-comparison-audit.json) · [Sonda SDK](sdk-admission.log) · [Ammissione prestazionale](protected-admission.log)

[Comandi](commands.txt) · [Sorgenti prima](prior-source-sha256.txt) ·
[Sorgenti misurati](candidate-source-sha256.txt) ·
[Sorgenti dopo l’aggiornamento della verifica](verification-source-sha256.txt) ·
[Identità Release](release-binary-identity.json) · [Impronte](SHA256SUMS)
