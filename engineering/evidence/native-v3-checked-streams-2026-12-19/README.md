# Percorsi BIGINT verificati, raggruppamenti e preparazione del commit V3

Evidenza `GFS-EVID-NATIVE-V3-CHECKED-STREAMS-20261219`.
Campagna Release del 19 dicembre 2026 su Apple M4 arm64, macOS 27.3
(26C62), APFS, Apple Clang build 21000503, SDK 270300, libc++ 220106.
Il confronto parte dall'esatto stato accettato nella
[campagna precedente](../native-v3-first-read-staging-2026-12-19/README.md),
rappresentato nel commit locale immutabile
`ead0ad65f4474d56cec16434dadbf3f7211893ab` con manifesto di produzione
SHA-256 `c5a0d1dcc00bef09204bccf883eed0fa25050f1ccf5a4852e391a0d9cac985b7`.
Il manifesto del candidato integrato è
`83a94da23c0b095b814b5f01aa8ccd7117d346c1910eebd8a35e53f7b977b1b6`.
Entrambi i bracci usano lo stesso compilatore, la stessa libreria di
riferimento e i percorsi nativi già ammessi su questa combinazione.

## Cambiamenti e obblighi verificati

- La preparazione di tabelle private BIGINT inline non nullable condivide
  la verifica del frame e l'ammissione dei tag con il decoder ordinario.
  I byte little-endian già controllati sono copiati nel record canonico
  della pagina e l'indice decodifica soltanto la propria chiave dopo
  aver verificato tutti i tag. Il controllo dei tag usa il kernel NEON
  esistente. Il buffer privato è l'unico proprietario nel percorso ammesso,
  con estensione, numero di righe, identità e larghezza verificati prima
  della lettura. Il fallback decodifica gli stessi byte verificati con il
  decoder ordinario. La validazione dei frame, il formato persistito,
  l'ordine del WAL e le sincronizzazioni rimangono quelli del modello
  di pubblicazione. [Righe private](../../../docs/spec/models/v3-private-sql-rows.md) ·
  [Sostituzione paginata](../../../docs/spec/models/v3-streamed-table-replacement.md).
- La ricerca puntuale consolidata usa un solo buffer per i gruppi di
  colonne. Dopo la verifica integrale di ogni blocco raggiunto, ricostruisce
  soltanto la lane richiesta. Il test confronta la sequenza di richieste
  con la lettura ordinaria, i valori nullable e signed, i tag e le geometrie
  malformate, ogni errore di lettura iniettato e il percorso attraverso
  più livelli della directory.
  [Segmenti durevoli](../../../docs/spec/models/v3-durable-column-segments.md).
- Il raggruppamento COUNT accumula contatori privati su al massimo 16
  gruppi residenti, con la stessa carica logica delle comparazioni. Un
  raggruppamento completo con una sola lane BIGINT non nullable, senza
  filtro o finestra, può trattenere i gruppi e il lavoro già verificati
  sull'identico epoch registrato. Le proiezioni, le espressioni, l'ordine
  e la proprietà dei risultati sono risolti nuovamente per ogni query.
  Le prove coprono collisioni, il diciassettesimo gruppo, limiti esatti di
  lavoro, errori aritmetici, query paginata e snapshot concorrenti.
  [Modello dei raggruppamenti](../../../docs/spec/models/v3-paged-keyed-count.md).
- I JOIN condividono il binding verificato dell'esatto epoch e riusano
  l'allocazione della riga proiettata; la directory delle righe decodifica
  le posizioni da una foglia immutabile dopo la sua validazione completa.
  La visita, le richieste alle pagine, i limiti e il primo errore osservato
  conservano gli obblighi dei percorsi ordinari.
  [JOIN](../../../docs/spec/models/v3-paged-joins.md) ·
  [Pagine delle righe](../../../docs/spec/models/v3-row-pages.md).

## Confronto SQL durevole

Cinque coppie a 1.000×3, tre a 100.000×30 e tre a 1.000.000×30.
I 55 processi verificano le sei query del carico stock, il rollback,
la riapertura, il numero di righe e il ritiro del WAL. Le letture
ripetute riportano la mediana delle cinque chiamate per processo.
Il riferimento include il checkpoint nel commit. Il picco RSS comprende
il processo intero. Le tabelle riportano le mediane per profilo; nel CSV
sono disponibili anche i rapporti appaiati per ogni metrica, i minimi e
i massimi di tali rapporti.

[Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/scale-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/scale-raw.jsonl.gz) ·
[Ambiente e impronte](scale-environment.json) · [Comandi effettivi](scale-commands.jsonl)

### 1.000 righe × 3 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 26,29 ms → 23,56 ms | 26,41 ms → 24,80 ms | 9,79 ms |
| Caricamento SQL | 1,20 ms → 1,24 ms | 1,26 ms → 1,19 ms | 591,67 µs |
| Commit e checkpoint | 17,87 ms → 17,62 ms | 17,93 ms → 16,44 ms | 10,56 ms |
| Consolidamento | — | 18,92 ms → 18,97 ms | — |
| Chiusura e riapertura | 4,26 ms → 3,62 ms | 4,35 ms → 3,94 ms | 813,67 µs |
| BEGIN, UPDATE e rollback | 38,33 µs → 40,33 µs | 44,50 µs → 59,04 µs | 16,75 µs |
| COUNT, prima | 161,92 µs → 150,92 µs | 221,33 µs → 231,33 µs | 16,88 µs |
| COUNT, ripetuto | 1,21 µs → 1,50 µs | 1,46 µs → 1,42 µs | 4,21 µs |
| SUM filtrata, prima | 161,00 µs → 152,75 µs | 233,79 µs → 254,83 µs | 51,04 µs |
| SUM filtrata, ripetuta | 1,79 µs → 2,17 µs | 2,21 µs → 2,21 µs | 40,58 µs |
| GROUP BY COUNT, prima | 267,00 µs → 252,25 µs | 367,62 µs → 336,00 µs | 177,29 µs |
| GROUP BY COUNT, ripetuta | 232,92 µs → 6,62 µs | 309,92 µs → 6,54 µs | 150,29 µs |
| Ricerca puntuale, prima | 58,38 µs → 60,29 µs | 123,96 µs → 100,42 µs | 10,29 µs |
| Ricerca puntuale, ripetuta | 1,33 µs → 1,46 µs | 1,62 µs → 1,62 µs | 5,17 µs |
| Finestra ordinata, prima | 161,88 µs → 150,29 µs | 257,92 µs → 239,88 µs | 45,54 µs |
| Finestra ordinata, ripetuta | 13,17 µs → 12,88 µs | 13,38 µs → 13,38 µs | 35,00 µs |
| Equi-join, primo | 249,12 µs → 201,83 µs | 660,58 µs → 432,88 µs | 43,29 µs |
| Equi-join, ripetuto | 43,00 µs → 21,04 µs | 50,75 µs → 20,21 µs | 20,75 µs |
| Picco RSS processo | 8,33 MiB → 8,33 MiB | 8,81 MiB → 8,92 MiB | 6,83 MiB |
| Dimensione logica file | 0,34 MiB → 0,34 MiB | 0,64 MiB → 0,64 MiB | 0,02 MiB |
| Allocazione fisica fixture | 0,34 MiB → 0,34 MiB | 0,64 MiB → 0,64 MiB | 0,02 MiB |

### 100.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 25,54 ms → 27,41 ms | 26,91 ms → 26,99 ms | 10,34 ms |
| Caricamento SQL | 424,94 ms → 427,92 ms | 423,03 ms → 432,21 ms | 323,69 ms |
| Commit e checkpoint | 205,08 ms → 140,07 ms | 199,21 ms → 137,92 ms | 32,22 ms |
| Consolidamento | — | 438,70 ms → 373,43 ms | — |
| Chiusura e riapertura | 4,99 ms → 5,41 ms | 5,02 ms → 5,65 ms | 860,17 µs |
| BEGIN, UPDATE e rollback | 52,29 µs → 70,58 µs | 51,54 µs → 76,00 µs | 23,75 µs |
| COUNT, prima | 6,41 ms → 5,21 ms | 6,12 ms → 5,08 ms | 2,54 ms |
| COUNT, ripetuto | 1,04 µs → 1,08 µs | 1,12 µs → 1,46 µs | 1,97 ms |
| SUM filtrata, prima | 19,13 ms → 17,97 ms | 13,73 ms → 13,12 ms | 5,26 ms |
| SUM filtrata, ripetuta | 1,88 µs → 1,54 µs | 1,79 µs → 1,79 µs | 5,23 ms |
| GROUP BY COUNT, prima | 19,14 ms → 16,52 ms | 14,09 ms → 12,69 ms | 20,08 ms |
| GROUP BY COUNT, ripetuta | 19,18 ms → 2,96 µs | 13,68 ms → 2,71 µs | 19,79 ms |
| Ricerca puntuale, prima | 84,83 µs → 72,25 µs | 401,08 µs → 271,54 µs | 52,29 µs |
| Ricerca puntuale, ripetuta | 2,25 µs → 2,17 µs | 2,50 µs → 2,58 µs | 23,58 µs |
| Finestra ordinata, prima | 17,20 ms → 15,76 ms | 26,79 ms → 26,14 ms | 171,50 µs |
| Finestra ordinata, ripetuta | 34,42 µs → 34,79 µs | 34,21 µs → 35,25 µs | 135,83 µs |
| Equi-join, primo | 132,92 µs → 74,46 µs | 130,38 µs → 82,54 µs | 40,29 µs |
| Equi-join, ripetuto | 42,33 µs → 15,96 µs | 42,17 µs → 15,12 µs | 17,62 µs |
| Picco RSS processo | 16,47 MiB → 16,61 MiB | 19,75 MiB → 19,38 MiB | 11,56 MiB |
| Dimensione logica file | 35,67 MiB → 35,67 MiB | 74,72 MiB → 74,72 MiB | 8,97 MiB |
| Allocazione fisica fixture | 35,67 MiB → 35,67 MiB | 80,67 MiB → 74,72 MiB | 8,97 MiB |

### 1.000.000 righe × 30 colonne

| Misura | V3 delta prima → dopo | V3 consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Apertura iniziale | 22,99 ms → 27,35 ms | 43,00 ms → 32,81 ms | 14,72 ms |
| Caricamento SQL | 4,21 s → 4,18 s | 4,19 s → 4,16 s | 3,22 s |
| Commit e checkpoint | 1,84 s → 1,17 s | 1,82 s → 1,19 s | 114,71 ms |
| Consolidamento | — | 4,01 s → 3,55 s | — |
| Chiusura e riapertura | 2,48 ms → 5,00 ms | 4,16 ms → 3,99 ms | 985,79 µs |
| BEGIN, UPDATE e rollback | 55,04 µs → 74,21 µs | 52,58 µs → 84,50 µs | 25,12 µs |
| COUNT, prima | 65,19 ms → 53,91 ms | 63,79 ms → 50,68 ms | 24,47 ms |
| COUNT, ripetuto | 1,00 µs → 1,92 µs | 1,12 µs → 1,00 µs | 23,53 ms |
| SUM filtrata, prima | 183,38 ms → 176,35 ms | 134,45 ms → 130,40 ms | 59,84 ms |
| SUM filtrata, ripetuta | 1,58 µs → 1,58 µs | 1,54 µs → 1,62 µs | 59,06 ms |
| GROUP BY COUNT, prima | 193,87 ms → 173,79 ms | 150,71 ms → 124,54 ms | 216,25 ms |
| GROUP BY COUNT, ripetuta | 191,66 ms → 3,33 µs | 148,27 ms → 3,25 µs | 211,31 ms |
| Ricerca puntuale, prima | 110,38 µs → 97,71 µs | 427,83 µs → 292,38 µs | 91,12 µs |
| Ricerca puntuale, ripetuta | 2,38 µs → 2,67 µs | 2,33 µs → 2,29 µs | 21,21 µs |
| Finestra ordinata, prima | 169,66 ms → 166,02 ms | 268,21 ms → 269,52 ms | 178,38 µs |
| Finestra ordinata, ripetuta | 34,96 µs → 36,62 µs | 34,75 µs → 35,79 µs | 132,88 µs |
| Equi-join, primo | 140,29 µs → 82,12 µs | 132,71 µs → 92,04 µs | 40,83 µs |
| Equi-join, ripetuto | 43,25 µs → 16,12 µs | 44,33 µs → 16,75 µs | 17,00 µs |
| Picco RSS processo | 16,58 MiB → 16,72 MiB | 19,42 MiB → 19,48 MiB | 11,78 MiB |
| Dimensione logica file | 354,98 MiB → 354,98 MiB | 743,92 MiB → 743,92 MiB | 89,72 MiB |
| Allocazione fisica fixture | 368,05 MiB → 368,05 MiB | 752,05 MiB → 752,05 MiB | 95,45 MiB |

## Risultati principali

A un milione di righe, il commit e checkpoint scendono del 36,3% in
mediana appaiata delta e del 35,5% in consolidato. La prima ricerca
puntuale consolidata scende da 427,83 a 292,38 µs. Il GROUP BY ripetuto
sugli otto valori del carico scende da 191,66 ms a 3,33 µs in delta
(56.879× sulla mediana appaiata) e da 148,27 ms a 3,25 µs in consolidato
(45.102×). La prima esecuzione raggruppata migliora del 10,0% e del 14,8%
in mediana appaiata. A 100.000 righe la stessa operazione ripetuta richiede
2,96 µs in delta e 2,71 µs in consolidato. Il JOIN stock ripetuto a un
milione di righe richiede 16,13 e 16,75 µs, rispetto ai 17,00 µs del
riferimento. La prima SUM resta di 176,35 e 130,40 ms rispetto ai 59,84 ms
del riferimento; il picco RSS varia di +0,66% e +0,32% in mediana appaiata.
Le dimensioni logiche e le allocazioni delle fixture sono identiche
tra i due bracci V3 nello stesso layout.

La prima finestra ordinata mantiene la traversata completa verificata.
A un milione di righe richiede 166,02 e 269,52 ms, rispetto ai 178,38 µs
del riferimento. Il commit resta circa dieci volte più lento del riferimento
nello stesso controllo durevole. La rappresentazione append-only e il
consolidamento mantengono le estensioni misurate rispettivamente di
354,98 e 743,92 MiB, rispetto a 89,72 MiB del riferimento. La riapertura
ha un'ampia variabilità: nel delta il rapporto appaiato varia da 0,87×
a 5,13×. Il picco RSS rimane superiore a quello del riferimento.

La mediana del COUNT ripetuto delta a un milione di righe passa da
1,00 a 1,92 µs. Nelle tre osservazioni del candidato compaiono singole
latenze di 6,75–10,50 µs nelle cinque ripetizioni, mentre le chiamate più
rapide di entrambi i bracci restano nell'intervallo 0,79–1,08 µs.
Il percorso del COUNT completato conserva la stessa verifica di binding
ed epoch e il controllo del sorgente e della compilazione non ha rilevato
un nuovo lavoro obbligatorio per quella lettura. Il dato resta registrato
come variazione misurata. Le latenze del rollback stock aumentano da
52,29 a 70,58 µs e da 51,54 a 76,00 µs a 100.000 righe, e da 55,04 a
74,21 µs e da 52,58 a 84,50 µs a un milione di righe, nei due layout.

## JOIN isolati

Il controllo indipendente riproduce le stesse fixture a 100.000×30,
cinque coppie per layout e per preparazione. I 40 processi confrontano
esattamente chiavi e celle emesse; le immagini sorgente sono identiche
prima e dopo ogni prova. La misura dopo finestra include soltanto il JOIN,
con la preparazione della finestra registrata separatamente.

| Carico | Delta prima → dopo | Consolidato prima → dopo |
| --- | ---: | ---: |
| Primo JOIN senza finestra | 17,16 ms → 16,01 ms | 33,62 ms → 25,04 ms |
| Primo JOIN dopo finestra | 164,79 µs → 115,29 µs | 169,83 µs → 111,17 µs |

Le mediane appaiate del JOIN iniziale variano del −6,2% e −25,5%, e
quelle dopo la finestra del −30,0% e −33,2%. Tutte le coppie migliorano
nelle quattro forme. Le latenze e la memoria di riapertura sono misurate
separatamente e restano nella tabella completa.

[Tabella JOIN](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/join-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/join-raw.jsonl.gz) ·
[Ambiente](join-environment.json)

## Pianificazione privata e pubblicazione durevole

Il controllo separato crea la stessa autorità privata BIGINT per entrambe
le revisioni con 30 colonne. Misura staging, pianificazione e pubblicazione
separatamente, con 5 coppie a 1.000 e 100.000 righe e 3 a un milione.
I 26 processi verificano tutti i valori dopo riapertura, tre chiavi, la root
attesa, l'estensione e il ritiro del WAL. Per ogni dimensione, ogni coppia
ha la stessa SHA-256 dell'intero file persistito.

| Un milione di righe × 30 | Prima | Dopo | Mediana appaiata |
| --- | ---: | ---: | ---: |
| Staging sorgente | 540,96 ms | 531,24 ms | −2,3% |
| Pianificazione | 1,278 s | 0,679 s | −47,0% |
| Pubblicazione WAL e main | 485,80 ms | 503,42 ms | +3,5% |
| Commit complessivo | 1,764 s | 1,183 s | −33,0% |
| Picco RSS a fine commit | 14,48 MiB | 14,42 MiB | −0,43% |
| Pagine preparate | 22.713 | 22.713 | 0% |

La riduzione proviene dalla preparazione del contenuto e dell'indice,
con la stessa quantità di pagine e la medesima immagine persistita.
La pubblicazione durevole conserva i trasferimenti e l'ordine delle
sincronizzazioni; in questa serie la sua latenza aumenta del 3,5% in
mediana appaiata, con rapporti tra 1,02× e 1,05×. I manifesti del sorgente
del controllo planner hanno gli stessi byte dei manifesti di scala e JOIN.

[Tabella planner](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/planner-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/planner-raw.jsonl.gz) ·
[Ambiente](planner-environment.json) · [Sorgente della prova](private-planner.cpp)

## Controllo diagnostico del rollback

La latenza del rollback stock è stata misurata con un controllo separato
su 100.000 righe × 30 colonne. Il probe prepara lo stesso census, la
stessa ricerca puntuale e la stessa finestra ordinata su una copia
immutabile della fixture. Confronta la prima transazione e la mediana
di altre 16 transazioni prima e dopo un JOIN esatto di preparazione.
Cinque coppie per layout e per preparazione danno 40 processi e 680
transazioni di rollback verificate. Tutte le immagini main e WAL hanno
le stesse impronte prima e dopo ciascun processo.

| Misura | Delta prima → dopo | Consolidato prima → dopo |
| --- | ---: | ---: |
| Primo rollback senza JOIN di preparazione | 78,29 → 79,54 µs | 78,17 → 79,21 µs |
| Primo rollback dopo JOIN | 59,08 → 74,79 µs | 59,88 → 78,71 µs |
| Rollback ripetuto senza JOIN | 25,98 → 25,98 µs | 25,81 → 26,19 µs |

Senza preparazione JOIN, le mediane appaiate del primo rollback sono
0,986× e 1,017×, e i rapporti di tutte le coppie si trovano tra 0,944×
e 1,060×. Dopo la preparazione si osservano 1,265× e 1,291×. Il JOIN
precedente riduceva il primo rollback a 0,744× e 0,783× della misura
senza JOIN. Nel candidato queste proporzioni sono 0,943× e 0,971×.
I rollback ripetuti sono entro il 2,1% in mediana appaiata nei quattro
controlli. La misura evidenzia la dipendenza dalla preparazione del
carico stock: il precedente JOIN eseguiva letture e decodifiche di
metadati che la nuova condivisione evita. Il meccanismo specifico di
cache CPU o di sistema operativo non è stato isolato. L'audit degli
owner del binding conferma la stessa identità e il trattenimento del
testimone puntuale. La somma delle cinque chiamate JOIN ripetute e del
rollback stock a un milione di righe scende da 290,12 a 170,96 µs in
delta e da 293,87 a 175,42 µs in consolidato (mediane delle osservazioni
combinate). Il controllo diagnostico lascia intatti i dati stock.

[Tabella rollback](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/rollback-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/rollback-raw.jsonl.gz) ·
[Ambiente](rollback-environment.json) · [Probe](rollback-control.cpp)

## Verifica integrata e limiti della qualificazione

Il validatore indipendente ricompone le fixture con una propria
implementazione aritmetica, confronta risultati, digest, dimensioni,
ordine delle coppie, impostazioni di durabilità e tutte le righe delle
tabelle CSV di scala e JOIN. Tutte le 95 osservazioni soddisfano gli
oracoli. Il controllo del planner verifica inoltre le 26 osservazioni
con immagini main e WAL confrontate byte per byte tramite le rispettive
impronte SHA-256.

- Release: 90 test superati.
- ASan/UBSan: 87 test superati.
- ThreadSanitizer: 25 test superati.
- Consumer C++23 Release e ASan/UBSan: entrambi superati.
- Analisi statica su tutti i target abilitati e controllo C++23: superati.
  L'analisi è stata ripresa nello stesso albero di build con cinque job
  dopo l'uscita delle altre compilazioni. I log conservano l'interruzione
  intenzionale e il completamento dell'inventario sullo stesso sorgente.

Il contratto [prestazionale protetto](../../../docs/spec/models/native-performance-invariants.md)
richiede la build macOS 26B131. Il runner ha restituito un esito
inconcludente su 26C62. Le osservazioni native di questa campagna usano
entrambi gli alberi Release effettivi sullo stesso host e i controlli
esatti descritti, senza modificare il contratto protetto. L'analisi,
le prove di errore e i sanitizzatori documentano gli esiti delle prove;
restano aperti la qualificazione fisica della durabilità e gli obblighi
formali di verifica indipendente.

[Validazione indipendente](validator-final.log) · [Ammissione](protected-admission.log)
· [Release](release-final-tests.log) · [ASan/UBSan](sanitizers-final-tests.log)
· [ThreadSanitizer](tsan-final-tests.log) · [Consumer Release](release-consumer.log)
· [Consumer ASan/UBSan](sanitizers-consumer.log) · [Analisi](analyze-resumed-build.log.gz)
· [Analisi prima della ripresa](analyze-final-build.log.gz)
· [Assurance](assurance.log) · [Formato](format.log) · [Documentazione](documentation.log)
· [Workflow](workflows.log) · [Doxygen](doxygen.log)

## Riproduzione e integrità

[Comandi](commands.txt) · [Sorgenti prima](prior-source-sha256.txt) ·
[Sorgenti candidato](candidate-source-sha256.txt) · [Patch candidato](candidate-source.patch.gz)
· [Commit locale](prior-snapshot-commit.txt) · [Impronte](SHA256SUMS)

Le otto tabelle e osservazioni originali sono conservate nel commit Git `085408cc8f5500aad824b50e36341d01e8ca40d3`. Il riferimento `codex/benchmark-archive-v3-checked-streams-20261219` conserva il commit ed è pubblicato sul remoto. [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/085408cc8f5500aad824b50e36341d01e8ca40d3/engineering/evidence/native-v3-checked-streams-2026-12-19/SHA256SUMS).
