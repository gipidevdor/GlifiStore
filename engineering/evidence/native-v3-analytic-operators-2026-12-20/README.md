# Operatori analitici V3 e accesso per intervallo di chiave

Evidenza `GFS-EVID-NATIVE-V3-ANALYTIC-20261220`.
Campagna Release nativa del 20 dicembre 2026 su Apple M4 arm64, 10 processori
logici, 16 GiB RAM, macOS 27.3 (26C62), APFS e Apple Clang 21.0.0.
Il confronto usa il checkout pulito immediatamente precedente
`42b34392ded75e1e10c3a2fac1613ef4fefd003d` e il
[manifesto candidato](candidate-source-sha256.txt) con SHA-256
`b917a9e5a1edef8c3953f8c2e6a6bfb5a94b7553e512b8896583538f84eaa249`.
La [patch finale](candidate-source.patch.gz) ricostruisce il cambiamento
nativo e i test finali a partire dal commit precedente. La [patch della prima verifica](initial-verification-source.patch.gz)
identifica gli stessi sorgenti produttivi con le fixture iniziali. Il
manifesto dei sorgenti produttivi continua a coincidere byte per byte.

## Rapporto e riproducibilità

Le misure appartengono alla campagna storica. I quattro file originali delle
osservazioni e delle statistiche sono conservati nel commit pubblicato `30ca77d2ab483967a78c1526266ab0fe849c64bd`.
Tutti coincidono byte per byte con le impronte originali e con il commit
immutabile. Le copie grezze e i CSV sono stati rimossi dal checkout corrente.
[Manifesto di integrità originale](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/SHA256SUMS). Il
[registro delle campagne](../../benchmark-retention.json) identifica le due
campagne accettate più recenti.

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/results.md), [1.150 righe statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/paired-summary.csv),
  [130 osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/paired-raw.jsonl.gz) e [validazione offline](validator.log).
- [Identità sorgenti e binarie](environment.json), [comandi](commands.jsonl),
  [esito](outcome.json) e [manifesto precedente](prior-source-sha256.txt).
- [Controllo ranking per proprietario](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/rank-owner/rank-owner-summary.csv),
  [36 osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-analytic-operators-2026-12-20/rank-owner/rank-owner-raw.jsonl),
  [oracolo e validazione](rank-owner/validator.log), [ambiente](rank-owner/environment.json),
  [comandi](rank-owner/commands.jsonl), [probe](rank-owner/rank_owner_probe.cpp) e
  [driver](rank-owner/paired_rank_owner.py).
- [Riproduzione](commands.txt), [impronte degli strumenti](tooling-sha256.txt),
  [compilazione Release](release-build.log.gz), [112 test Release](release-tests.log),
  [112 test ASan/UBSan](asan-tests.log) e [ammissione al gate protetto](protected-admission.log).
- [Analisi statica di tutti i target nativi abilitati](analyze-build.log.gz),
  [analisi finale delle fixture](analyze-final-tests.log) e [test Debug finali](final-debug-tests.log).
- [ThreadSanitizer iniziale](tsan-initial-tests.log), [prima ripetizione](tsan-refined-tests.log)
  e [ripetizione finale dei due casi](tsan-final-tests.log).
- [Pubblicazione locale Doxygen](doxygen-publication.log), [assurance](assurance.log),
  [policy documentale](documentation.log), [workflow](workflows.log) e [pulizia](cleanup.log).

La campagna principale conserva le query analitiche e la sequenza del
confronto completo precedente. Le misure usano 1.000, 10.000 e 100.000 righe
analitiche con 5, 3 e 3 coppie indipendenti e cinque forme durevoli di scala
con 3 coppie, fino a 1.000.000 righe e 30 colonne. Ogni coppia ruota i cinque
bracci prior e candidato delta, prior e candidato consolidato, riferimento.
Tutte le 130 osservazioni hanno superato l'oracolo originale, e un validatore
indipendente ha riscontrato 1.150 righe, comandi effettivi, impronte, campioni e
riepiloghi. Il controllo isolato di ranking aggiunge 36 osservazioni,
180 SELECT e 23.040 righe con chiave e rango verificati integralmente.
Le sue 72 righe statistiche sono state ricalcolate indipendentemente.

## Risultati principali

| Carico, 100.000 righe | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Ordinamento completo non indicizzato | 4.410,951 → 41,239 ms | 4.402,804 → 42,225 ms | 33,724 ms |
| JOIN raggruppato | 1.538,169 → 121,159 ms | 1.537,728 → 123,030 ms | 23,734 ms |
| ROW_NUMBER su 128 righe | 381,276 → 0,102 ms | 385,073 → 0,133 ms | 0,128 ms |
| Scansione completa | 24,647 → 23,309 ms | 26,827 → 25,250 ms | 11,021 ms |
| JOIN limitato a tre relazioni | 166 → 144 µs | 260 → 243 µs | 42 µs |
| Durata totale del processo | 19,135 → 0,591 s | 19,108 → 0,603 s | 0,234 s |
| CPU totale attribuita | 19,105 → 0,582 s | 19,084 → 0,594 s | 0,232 s |
| Energia attribuita | 23,024 → 0,787 J | 23,088 → 0,804 J | 0,324 J |
| Scritture attribuite | 63,246 → 34,160 MiB | 58,742 → 34,160 MiB | 4,781 MiB |
| Picco RSS | 37,609 → 28,547 MiB | 35,969 → 37,188 MiB | 26,594 MiB |

Le mediane del delta implicano circa 107 volte per l'ordinamento e 12,7
volte per il JOIN raggruppato. Il ranking nella sequenza migliora di circa
3.740 volte; nel consolidato di circa 2.906 volte. Le mediane del riferimento
sono 33,724 ms, 23,734 ms e 0,128 ms. La durata completa di processo diminuisce
circa 32 volte in entrambi i layout. I contatori di risorse descrivono
l'attribuzione al processo. Il picco RSS in delta diminuisce del 24,1%, mentre
il consolidato mostra un aumento del 3,4% fra le mediane; la mediana dei
rapporti accoppiati consolidati vale 0,977 con intervallo [0,809, 1,034].
La dimensione logica dei file è identica nelle coppie native.

Il controllo del ranking su un proprietario appena pubblicato misura
385,612 → 0,241 ms in delta e 395,498 → 0,302 ms consolidato, a 100.000 righe.
Dopo la riapertura, la prima query misura rispettivamente 386,159 → 8,678 ms
e 388,485 → 11,504 ms. Le ripetute misurano 385,311 → 0,082 ms e
390,386 → 0,108 ms. Il test esclude caricamento, apertura e oracolo dalla
latenza della SELECT. Le cache fisiche restano sotto il controllo del
sistema operativo. Tutte le mediane migliorano, con una coppia a 1.000
righe consolidate dopo riapertura a 1,353 volte il precedente.

## Decisioni algoritmiche e limiti

- [Ordinamento](../../../docs/spec/models/v3-paged-statement-results.md#bounded-resident-fixed-width-ordering).
  Un vettore di ordini a 32 bit e celle BIGINT dirette utilizza entro 4 MiB
  le quote preesistenti di payload e chiavi. Il confronto qualificato
  conserva addebito e precedenza del primo errore. Per N righe, P colonne e K
  chiavi, il costo è O(NP + N log N · K + OP) per O righe restituite. Sparisce
  l'I/O temporaneo durante i confronti. Dominio dei valori con segno, pareggi, proiezioni
  larghe o nullable e saturazione delle quote hanno test dedicati.
- [Ranking](../../../docs/spec/models/v3-paged-ranking-range.md).
  La testimonianza osservata sull'epoch del proprietario permette la
  navigazione verso un intervallo esatto di massimo 128 chiavi. Il seek costa
  O(H + KW) con altezza H, K righe selezionate e W colonne. In assenza della
  testimonianza, un cursore indipendente verifica il completo input in
  O(NW), conservando O(KW) celle e riusando il limite originario di lavoro.
  Query più ampie e forme non qualificate mantengono il percorso ordinario.
- [JOIN e gruppi](../../../docs/spec/models/v3-paged-grouping.md#repeated-signed-key-membership).
  Finestre private da 16 KiB riducono la frequenza dei trasferimenti. Per
  gruppi ripetuti fino a 16 chiavi BIGINT, un testimone legato alla topologia
  conserva nodo e costo dei confronti. Hit costante, miss O(log(G+1)),
  spazio aggiuntivo costante. I gruppi conservano la catena dei membri e
  l'ordine originale degli aggregati. Test con 16/17 gruppi, collisioni,
  NULL, limite di lavoro e scritture parziali esercitano i confini.

Il controllo al milione conferma due file da 354,984 e 743,922 MiB con una
mediana di caricamento SQL di 350.238 e 349.886 righe/s. La latenza commit e
checkpoint resta circa 1,03/1,04 s contro 0,109 s del riferimento. Il picco
RSS misura 13,422/14,266 MiB. Le query ripetute di COUNT e di ricerca puntuale
mostrano variazione nell'ordine dei microsecondi, con la mediana della COUNT
consolidata a circa 1,2 µs (rapporto appaiato 1,218) e della ricerca puntuale
consolidata a 2,5 µs (rapporto 1,220). Le piccole regressioni osservate e
l'intervallo completo sono conservati nei CSV.

## Verifiche integrate

Release e ASan/UBSan hanno superato 112 test ciascuno sui sorgenti
produttivi misurati, con le fixture iniziali estese. L’intero profilo
ThreadSanitizer ha superato 32 dei 34 casi e raggiunto il limite di 60 s
nei due test combinati di ranking e grouping. La prima razionalizzazione
delle fixture ha conservato i confini logici e ridotto il lavoro duplicato,
ma il ranking ha raggiunto ancora il timeout e l’asserzione sul messaggio
di divisione intera era imprecisa. La versione finale corregge la
diagnostica attesa e usa al massimo due partecipanti indipendenti, ciascuno
con un proprietario di scratch e handle SQL distinti. I due casi ripetuti
sotto TSan hanno completato le verifiche entro i limiti in 52,21 e 46,76 s; i 34 casi del profilo
sono stati coperti da esiti positivi tra il run integrato e la ripetizione.
I test Debug finali e l’analisi statica rieseguita sulle fixture aggiornate
sono passati. Nessun sorgente produttivo o confine di misurazione è stato
modificato dopo le osservazioni Release.

Il gate protetto resta inconcludente sulla build macOS 26C62 invece della
build ammessa 26B131. Le misure sono evidenza locale comparativa. I divari
residui includono concorrenza, commit e occupazione del file, JOIN aggregati
con molti gruppi o chiavi generiche, prima lettura e scansioni partizionate.
I nuovi percorsi conservano il formato V3 e la semantica SQL e transazionale.
Le prestazioni su forme diverse, verifica formale, durabilità fisica e
qualificazione di piattaforma rimangono obblighi distinti.
