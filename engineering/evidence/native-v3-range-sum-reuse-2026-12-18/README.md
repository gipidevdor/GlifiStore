# Riuso delle verifiche V3 per intervalli ordinati, SUM e WAL

Evidenza `GFS-EVID-NATIVE-V3-RANGE-SUM-REUSE-20261218`.
Campagna locale Release della notte 18–19 dicembre 2026 su Apple M4 arm64,
macOS 27.3 (26C62), APFS, Apple Clang 21 build 21000503, SDK 27.3 e
libc++ 220106. Le osservazioni finali sono state raccolte il 19 dicembre
fra le 00:16 e le 00:29 (ora locale). I due bracci derivano dalla revisione
[66d028b](https://github.com/gipidevdor/GlifiStore/commit/66d028b801992ffdd960a44f2c1494009d8442ba).
I manifesti identificano i sorgenti compilati, la patch ricostruisce il
candidato e ciascun runner registra i binari, le librerie, gli input e i
comandi eseguiti. Le tabelle riportano le mediane per profilo. Le mediane
dei rapporti sono calcolate all'interno delle coppie.

## Ammissione del percorso nativo di confronto

Durante la ricognizione iniziale, il precedente controllo ammetteva solo
Apple Clang build 21000401 con SDK 27.2 o 27.3. Il compilatore corrente
21000503 selezionava il percorso ordinario in entrambi i bracci. La prima
serie, poi interrotta, ha osservato circa 1,28 s per il COUNT raggruppato
ripetuto su 100.000 righe in delta. Questa osservazione identifica il
costo del fallback e resta fuori dalle tabelle accettate.

L'audit confronta le impronte dei 903 header libc++ raggiunti, le nove
implementazioni preprocessate di confronto, ordinamento e membership,
e le effettive opzioni di compilazione Release. Coincidono tutte le
impronte degli header e dei corpi, anche sotto le opzioni Release; fra le
sette macro storiche selezionate varia solo `__apple_build_version__`
(21000401 → 21000503). Il confronto fra la sonda attuale e la sua
espansione Release verifica inoltre le macro libc++ raggiunte. Questa
verifica ha dato esito positivo. La sonda nativa conferma l'attivazione
e gli addebiti di confronti sui quattro punti 23, 24, 128 e 129 righe.

Il controllo ora ammette anche la coppia esatta compilatore 21000503 e
SDK 270300, con libc++ 220106, Apple arm64 e le condizioni già stabilite
per hardening e randomizzazione. Le altre combinazioni mantengono il
percorso ordinario. La revisione precedente nel confronto finale resta
quella effettiva, con tale coppia compiler/SDK esclusa. Le differenze
misurate comprendono quindi la riammissione del percorso nativo
specifico, oltre ai nuovi riusi. Il COUNT raggruppato è particolarmente
sensibile a questa condizione.

[Audit](current-comparison-audit.json) · [Esito audit](current-comparison-audit.log) ·
[Sonda di attivazione](sdk-admission.log)

## Carichi di riferimento durevoli

Cinque coppie a 1.000 righe × 3 colonne, tre a 100.000 × 30 e tre a
1.000.000 × 30, per entrambi i layout V3 e il motore SQL di riferimento.
Sono stati accettati tutti i 55 processi previsti.
Ogni processo verifica le sei query, il rollback puntuale, la riapertura
ed il ritiro del WAL. Ogni misura di lettura ripetuta riassume cinque
chiamate nello stesso processo. Il commit del riferimento comprende il
checkpoint. Il picco RSS appartiene all'intero processo, dalla creazione
alla riapertura.

### 100.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT raggruppato, prima chiamata | 1,28 s → 19,22 ms | 1,28 s → 14,84 ms | 20,34 ms |
| COUNT raggruppato, ripetuto | 1,28 s → 19,28 ms | 1,28 s → 13,81 ms | 19,86 ms |
| SUM filtrato, prima chiamata | 35,17 ms → 35,03 ms | 26,48 ms → 26,56 ms | 5,34 ms |
| SUM filtrato, ripetuto | 35,08 ms → 1,79 µs | 24,38 ms → 1,75 µs | 5,26 ms |
| Finestra ordinata di 128 righe, prima chiamata | 18,00 ms → 15,81 ms | 38,64 ms → 37,24 ms | 167,25 µs |
| Finestra ordinata, ripetuta | 34,58 µs → 35,54 µs | 34,83 µs → 35,62 µs | 138,00 µs |
| Self-join su 16 chiavi, prima chiamata | 42,53 ms → 127,71 µs | 33,26 ms → 131,42 µs | 40,04 µs |
| Self-join, ripetuto | 45,83 µs → 38,46 µs | 41,25 µs → 43,21 µs | 16,79 µs |
| Commit e checkpoint | 201,19 ms → 202,98 ms | 202,91 ms → 202,28 ms | 35,16 ms |
| Picco RSS | 17,25 MiB → 16,34 MiB | 20,19 MiB → 19,23 MiB | 11,52 MiB |

A 100.000 righe il SUM ripetuto riusa la verifica precedente e il rapporto
appaiato riferimento/candidato è circa 2.955 in delta e 3.026 in
consolidato; l'intervallo comprende binding e restituzione del risultato.
Il vantaggio dipende dalla stessa query ammessa sul medesimo epoch.
Il primo join dopo la finestra si riduce di circa 333× e 251× rispetto
alla revisione precedente. Il riferimento rimane circa tre volte più
veloce su tale prima chiamata. Il picco RSS si riduce del 5,2% e 4,7% in
mediana appaiata. Il commit resta intorno a 202 ms rispetto a 35 ms del
riferimento. La riapertura consolidata cresce da 4,10 a 5,86 ms (rapporto
appaiato 1,26) in queste tre coppie.

### 1.000.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| COUNT raggruppato, prima chiamata | 12,62 s → 206,97 ms | 12,65 s → 154,89 ms | 211,68 ms |
| COUNT raggruppato, ripetuto | 12,59 s → 207,15 ms | 12,68 s → 155,63 ms | 211,76 ms |
| SUM filtrato, prima chiamata | 363,80 ms → 366,02 ms | 272,55 ms → 269,56 ms | 59,28 ms |
| SUM filtrato, ripetuto | 364,38 ms → 2,25 µs | 273,02 ms → 1,88 µs | 60,13 ms |
| Finestra ordinata di 128 righe, prima chiamata | 179,16 ms → 177,85 ms | 384,74 ms → 380,15 ms | 171,58 µs |
| Finestra ordinata, ripetuta | 35,46 µs → 36,75 µs | 36,71 µs → 34,33 µs | 137,50 µs |
| Self-join su 16 chiavi, prima chiamata | 450,31 ms → 148,17 µs | 345,21 ms → 139,21 µs | 39,12 µs |
| Self-join, ripetuto | 42,04 µs → 44,00 µs | 46,25 µs → 40,38 µs | 17,08 µs |
| Commit e checkpoint | 1,84 s → 1,84 s | 1,83 s → 1,81 s | 116,78 ms |
| Picco RSS | 24,59 MiB → 16,48 MiB | 22,23 MiB → 19,38 MiB | 11,75 MiB |

A un milione di righe il SUM ripetuto rimane nell'ordine dei microsecondi
sullo stesso epoch. Il primo join nel profilo di scala beneficia della
finestra precedente e scende sotto 150 µs in entrambi i layout. I picchi
RSS si riducono del 32,7% e 13,1% in mediana appaiata; la riammissione del
percorso di raggruppamento contribuisce alla minore memoria temporanea.
La prima somma, la prima finestra e il commit rappresentano ancora i
divari maggiori. Il commit dura circa 1,8 s contro 117 ms del riferimento.
La riapertura richiede 4,48 ms e 4,23 ms contro 0,99 ms del riferimento.
La dimensione logica del file resta 354,98 MiB in delta e 743,92 MiB dopo
consolidamento, contro 89,72 MiB del riferimento.

Il controllo da 1.000 × 3 mostra un SUM ripetuto di 224,71 → 2,08 µs in
delta e 293,58 → 1,96 µs dopo consolidamento. Il riferimento misura
34,75 µs. Il COUNT raggruppato ripetuto scende da 312,29 a 235,21 µs e
da 376,58 a 267,04 µs. Il costo modesto della prima finestra passa da
136,58 a 156,00 µs in delta e da 209,71 a 211,88 µs in consolidato.
Il picco RSS scende da 8,58 a 8,22 MiB e da 9,08 a 8,72 MiB rispettivamente.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/scale-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/scale-raw.jsonl.gz) ·
[Ambiente](scale-environment.json)

Il SUM diretto BIGINT con predicato sulla stessa colonna può riusare i
risultati completati sotto il medesimo proprietario registrato ed epoch
del file. Si riaddebitano i passi logici della selezione e della somma esatta;
il primo attraversamento controllato conserva l'ordine degli overflow.
Il primo SUM e la prima finestra stabiliscono le proprie verifiche tramite
le scansioni ordinarie. La riammissione del percorso nativo concorre alle
differenze complessive del profilo. La finestra completa ascendente verifica anche la monotonia
necessaria per riusare i valori nei successivi operandi derivati coperti.
La selezione delle proiezioni usa le colonne esatte già verificate e
restituisce proprietari indipendenti. I limiti delle cache e la validazione
sull'epoch impediscono il riuso su dati o forme incompatibili. Si conservano
l'intero costo di binding, gli addebiti SQL ed i percorsi ordinari.
L'UPDATE iniziale può riusare i metadati nativi vincolati all'epoch. Nei
layout delta e consolidato il cursore selettivo rende disponibile anche
la chiave verificata delle righe escluse dall'intervallo.

## Prima esecuzione del join dopo una finestra di copertura

Il runner isolato prepara, con l'eseguibile Release precedente, un file
V3 di 100.000 × 30 per ciascun layout. Tutti i bracci interrogano gli
stessi byte del file e del WAL vuoto. Le impronte prima e dopo ogni
osservazione verificano l'assenza di modifiche. Un nuovo processo apre
il database e sceglie fra il join immediato e il join preceduto dal
`SELECT *` ordinato di 128 righe che copre le 16 chiavi del join. Il
cronometro del join include solo `read_workload` per quel join, con la
stessa fixture, lo stesso SQL e la stessa materializzazione del benchmark
ordinario. Apertura e finestra facoltativa hanno misure distinte. Si
alternano i quattro profili durante ciascuna delle tre coppie per layout. La verifica del risultato
confronta ogni cella con la fixture e l'impronta con l'oracolo Python.
La cache del filesystem può essere calda per le comuni verifiche delle
impronte. Il picco RSS include apertura, eventuale finestra e join.

| Layout | Stato iniziale del join | Prima | Candidato | Rapporto mediano appaiato |
| --- | --- | ---: | ---: | ---: |
| Delta | Senza finestra | 45,54 ms | 46,16 ms | 1,0104 |
| Delta | Dopo finestra | 42,80 ms | 161,83 µs | 0,0038 |
| Consolidato | Senza finestra | 34,74 ms | 34,87 ms | 1,0252 |
| Consolidato | Dopo finestra | 34,92 ms | 162,33 µs | 0,0047 |

Il primo join del benchmark di scala segue la finestra ordinata. La
misura isolata distingue questa opportunità dalla prima esecuzione su un
proprietario privo di tale verifica completata. Il costo di preparazione
necessario alla finestra rimane distinto dal tempo del join. Tutti i 24
processi hanno verificato esattamente le 16 righe del join (impronta
`3237253defecbcc5`) e, quando richiesta, la finestra di 128 righe × 30
colonne (impronta `f44e586a95a2f71d`).

Il join isolato sul candidato impiega 46,16 ms in delta e 34,87 ms in
consolidato senza finestra precedente. Dopo la finestra richiede 161,83 e
162,33 µs. I rapporti appaiati per la stessa modalità rispetto al sorgente
precedente sono 1,010 e 1,025 senza finestra, 0,0038 e 0,0047 dopo la
finestra. Preparare la finestra costa a parte 17,73 ms in delta e 37,08 ms
in consolidato (17,43 e 37,80 ms prima). I picchi RSS del candidato senza
finestra e dopo finestra sono rispettivamente 6,80 e 6,98 MiB in delta,
6,95 e 7,61 MiB in consolidato.

[Tabella join](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/join-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/join-raw.jsonl.gz) ·
[Ambiente](join-environment.json)

## Commit di immagini WAL preparate

Sette coppie per forma. Il cronometro include il commit e il ritiro del WAL
su immagini già preparate in staging o residenti. Il percorso staged e
la recovery leggono e verificano l'intero frame corrente. Dal CRC verificato
del frame si deriva il CRC della stessa pagina incorporata dopo il
contributo del prefisso, con tabelle di traslazione fisse. Si confronta
il valore ottenuto con la sostituzione little-endian del CRC della pagina.
Ogni verifica della forma, dell'estensione, del padding, della destinazione
e dell'ordine di pubblicazione continua nel suo punto ordinario. La pagina
letta direttamente conserva il controllo integrale dei propri byte. Si
elimina una scansione CRC dell'intera pagina per ogni frame decodificato,
con 1 KiB di tabelle costanti condivise. Il confronto verifica le immagini
persistite mediante un codificatore indipendente e usa il commit su
immagini residenti come controllo. Il codice della sonda è quello
precedente; il runner estrae dal test della revisione effettiva solo le
funzioni indipendenti del codec, escludendo il test separato dei CRC nativi.
Il confronto con la fixture storica conferma la stessa ricorrenza per
prefisso zero, che è il caso usato dalla sonda. Il runner misura il commit, e il
recupero mantiene la semantica verificata dai test di recovery.

| Immagini | Frame | Prima | Candidato | Rapporto mediano appaiato | Picco RSS prima → dopo |
| --- | ---: | ---: | ---: | ---: | ---: |
| Staging, coda corta | 3 | 15,07 ms | 15,15 ms | 0,983 | 4,11 MiB → 4,11 MiB |
| Staging, coda contigua | 4.097 | 115,25 ms | 109,22 ms | 0,956 | 4,17 MiB → 4,17 MiB |
| Residenti, coda contigua | 4.097 | 76,53 ms | 73,89 ms | 0,969 | 68,03 MiB → 68,03 MiB |

Nei 42 processi accettati la coda staged da 4.097 frame passa da 115,25 a
109,22 ms, con rapporto mediano appaiato 0,956 (intervallo osservato
0,846–1,019) e picco RSS invariato a 4,17 MiB. Il caso corto da tre frame
ha rapporti fra 0,870 e 1,149. Il controllo residente da 4.097 frame ha
rapporti fra 0,916 e 1,082. Le dimensioni del file coincidono in ogni
forma e il WAL è vuoto dopo commit e riapertura. La variazione fra le
coppie limita la stima del guadagno end-to-end del commit; il risultato
per il caso staged grande è una riduzione mediana appaiata del 4,4%.

[Tabella staged](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/staged-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/staged-raw.jsonl.gz) ·
[Ambiente](staged-environment.json)


## Archivio Git

Le sei tabelle e osservazioni originali sono conservate nel commit Git `ead0ad65f4474d56cec16434dadbf3f7211893ab`. Il riferimento locale `codex/benchmark-archive-v3-range-sum-reuse-20261218` conserva il commit fino alla pubblicazione remota. I collegamenti immutabili saranno disponibili sul remoto dopo tale pubblicazione. [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/ead0ad65f4474d56cec16434dadbf3f7211893ab/engineering/evidence/native-v3-range-sum-reuse-2026-12-18/SHA256SUMS).

I dati storici si recuperano anche dal riferimento locale con `git show`, per esempio

```sh
git show ead0ad65f4474d56cec16434dadbf3f7211893ab:engineering/evidence/native-v3-range-sum-reuse-2026-12-18/scale-summary.csv
```

## Qualificazione e riproduzione

Il profilo prestazionale protetto esige macOS 26B131. L'host corrente 26C62
ha prodotto il verdetto inconclusivo per ambiente incompatibile; i limiti,
il baseline e i casi prescritti restano quelli del contratto. Le
osservazioni locali riguardano il confronto fra i due sorgenti sulla
medesima configurazione nativa e i confini di misura descritti sopra.

[Ammissione prestazionale](protected-admission.log) · [Comandi](commands.txt)

Sul candidato finale passano 89 test Release, 86 ASan/UBSan e 24
ThreadSanitizer. L'analisi statica di tutti i target abilitati supera
sia la verifica completa sia quella incrementale dopo la riammissione.
Passano entrambi i consumer dei pacchetti installati.

[Release](release-final-tests.log) · [ASan/UBSan](sanitizers-final-tests.log) ·
[ThreadSanitizer](tsan-final-tests.log) ·
[Consumer Release](release-final-consumer.log) ·
[Consumer ASan/UBSan](sanitizers-final-consumer.log) ·
[Analisi statica completa](analyze-build.log.gz) ·
[Analisi dopo riammissione](analyze-readmission-build.log.gz)

Passano i controlli finali di formattazione, documentazione e workflow,
oltre alla generazione del sito con l'API Doxygen.
[Formato](format.log) · [Documentazione](documentation.log) ·
[Workflow](workflows.log) · [Doxygen](doxygen.log)

[Sorgenti precedenti](prior-source-sha256.txt) ·
[Sorgenti del candidato](candidate-source-sha256.txt) ·
[Patch del candidato](candidate-source.patch.gz) ·
[Fixture join](stock-fixture.inc.gz) · [Fixture WAL](wire-fixture.inc.gz) ·
[Integrità dei file](SHA256SUMS)
