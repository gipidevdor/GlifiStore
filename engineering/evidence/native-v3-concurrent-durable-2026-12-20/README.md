# Concorrenza dei lettori, commit durevole e scansioni V3

Evidenza `GFS-EVID-NATIVE-V3-CONCURRENT-DURABLE-20261220`.
Campagna Release nativa iniziata il 20 dicembre 2026 su Apple M4 arm64,
10 processori logici, 16 GiB RAM, macOS 27.3 (26C62), APFS e Apple Clang 21.0.0.
Il confronto parte dal checkout pulito pubblicato
`93773cc7d82d485f4101a90e3c3742e0a5db51c7`. Il
[manifesto candidato](candidate-source-sha256.txt) identifica 199 file con
SHA-256 `f97f29a9754d7ba726b0a83986ed6327fadd878f3c4dcdec1770b973301ad34b`.
La [patch finale](candidate-source.patch.gz) ricostruisce i cambiamenti
nativi e i test a partire dalla revisione precedente. La [patch della prima
verifica](initial-verification-source.patch.gz) conserva la forma iniziale
della fixture concorrente. Entrambe hanno lo stesso manifesto produttivo.

## Rapporto e riproducibilità

Le misure appartengono alla campagna storica. I dati grezzi e la tabella
statistica originali coincidono byte per byte con il commit pubblicato `30ca77d2ab483967a78c1526266ab0fe849c64bd`.
Le due copie sono state rimosse dal checkout corrente.
[Manifesto di integrità originale](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/SHA256SUMS). Il
[registro delle campagne](../../benchmark-retention.json) identifica le due
campagne accettate più recenti.

- [Rapporto completo](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/results.md), [statistiche CSV](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/paired-summary.csv),
  [osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/30ca77d2ab483967a78c1526266ab0fe849c64bd/engineering/evidence/native-v3-concurrent-durable-2026-12-20/paired-raw.jsonl.gz) e [validazione offline](validator.log).
- [Identità sorgenti e binarie](environment.json), [comandi](commands.jsonl),
  [esito](outcome.json), [manifesto precedente](prior-source-sha256.txt).
- [Riproduzione](commands.txt), [impronte degli strumenti](tooling-sha256.txt),
  comandi di compilazione [precedenti](prior-compile-commands.json.gz) e
  [candidati](candidate-compile-commands.json.gz), [build Release](release-build.log.gz).
- [Test Release](release-tests.log), [ASan/UBSan](asan-tests.log),
  [ThreadSanitizer](tsan-tests.log) e inventario [34 casi](tsan-inventory.log).
  Analisi statica [iniziale](analyze-initial-build.log.gz) e [finale](analyze-build.log.gz),
  [test Debug finale](final-debug-tests.log).
- [Controllo breve](final-smoke-validator.log), [ammissione al gate protetto](protected-admission.log),
  [formato](format.log) e [assurance](assurance.log).
- [Pubblicazione locale Doxygen](doxygen-publication.log), [policy documentale](documentation.log),
  [workflow](workflows.log) e [pulizia](cleanup.log).

La matrice completa ruota cinque bracci sullo stesso host (precedente e
candidato per delta e consolidato, riferimento), con identici input,
oracoli, impostazioni di durabilità e confini di misura. I risultati
riportano mediane per braccio, mediane dei rapporti delle coppie, minimo e
massimo dei rapporti osservati. Le prove brevi finali verificano 40
osservazioni in otto profili e 986 righe statistiche ricalcolate; sono un
controllo di correttezza, senza ulteriore campagna grezza conservata.

## Decisioni algoritmiche

- [Concorrenza](../../../docs/spec/models/v3-concurrent-select.md).
  Le SELECT indipendenti acquisiscono una delle corsie limitate da P,
  con 1 ≤ P ≤ 16 e default nativo 1–8, poi l'accesso condiviso all'autorità
  del file. Il writer è esclusivo. La corsia conserva cache e proprietari
  disgiunti, senza polling né cache per thread illimitate. Il costo di
  ammissione è O(P), più attesa dipendente dallo scheduler. Il costo del
  piano logico e la quota per singola SELECT sono quelli originari.
- [Riuso puntuale](../../../docs/spec/models/v3-paged-table-read.md#bounded-native-point-page-memo).
  Su binding nonnullable BIGINT ammessi, fino a otto immagini con ruoli
  distinti e due hit esatti per binding, riferimenti qualificati dallo
  stesso owner e generazione. Immagini nuove diventano riusabili solo a
  lookup completo. Gli addebiti per pagina e le verifiche downstream
  rimangono in ordine. Il costo di ricerca nelle immagini è costante;
  memoria aggiuntiva per immagini al massimo 8 × 16 KiB × P, fino a 2 MiB.
- [Commit](../../../docs/spec/models/v3-private-commit-staging.md).
  Dopo la promozione del prefisso, lo staging SQL trasferisce gruppi da
  64 pagine e mantiene la coda privata limitata a 1 MiB. Ritiene la coda
  finché il trasferimento riesce. Il [checksum WAL](../../../docs/spec/models/v3-bulk-commit-transfer.md)
  si compone dal CRC della pagina residente immutabile e dal prefisso;
  il WAL effettivo continua a essere controllato sui byte realmente letti.
  Per F pagine la complessità del trasporto e l'I/O restano O(F·B), con B
  dimensione pagina e meno trasferimenti di staging. Il commit mantiene
  le quattro sincronizzazioni e lo stesso formato canonico.
- [JOIN](../../../docs/spec/models/v3-paged-joins.md) e
  [raggruppamento](../../../docs/spec/models/v3-paged-grouping.md).
  Per i JOIN interni ammessi, una coordinata da 8 byte identifica due
  ordini vincolati. Per M match e W colonne, lo staging delle coppie scende
  a O(M) celle di coordinata; l'acquisizione dei payload richiesti costa
  in funzione delle celle effettivamente visitate. Il matcher, gli
  addebiti e i limiti dell'intermedio rimangono comuni. Il percorso usa
  frame sorgente BIGINT a passo verificato e le cache tipizzate limitate.
- [Risultati](../../../docs/spec/models/v3-paged-statement-results.md)
  e [TEXT overflow](../../../docs/spec/models/v3-overflow-leaf.md).
  Il cursore nativo trasferisce righe complete già ammesse quando la
  proiezione conserva l'identità delle colonne. Ogni pagina overflow
  richiede una sola validazione dell'envelope e copia i soli byte di valore
  verso il risultato privato. Il costo resta proporzionale ai byte
  verificati e restituiti, eliminando una copia e una verifica di pagina.

I percorsi ordinari gestiscono schemi o forme SQL fuori dall'ammissione.
Le testimonianze riusate dipendono da un proprietario immutabile registrato;
la cache non estende le quote di lavoro o di lettura. Il file V3 e le regole
SQL di visibilità, rollback, poison e recovery conservano il loro contratto.

## Risultati principali

Tutte le 355 osservazioni dei 25 profili hanno superato gli oracoli.
Il validatore indipendente riscontra 3.386 righe statistiche, 199 file
sorgente per braccio, le identità degli otto binari, il piano e i comandi
ordinati. Le misure di latenza e throughput conservano le popolazioni
indipendenti. La tabella riassume i carichi a maggiore impatto.

| Carico | Delta prima → dopo | Consolidato prima → dopo | Riferimento |
| --- | ---: | ---: | ---: |
| Letture/s, 8 client | 28.524 → 276.793 | 16.913 → 240.344 | 359.272 |
| Letture/s, 1 client | 29.466 → 63.042 | 17.350 → 48.954 | 248.967 |
| Mixed, scritture/s con checkpoint | 59,56 → 59,32 | 59,21 → 59,66 | 250,53 |
| Commit e checkpoint, 1M × 30 | 1.057,242 → 897,484 ms | 1.017,857 → 891,159 ms | 108,266 ms |
| Caricamento SQL, 1M × 30, righe/s | 349.064 → 345.336 | 349.932 → 346.701 | 311.789 |
| Caricamento durevole completo, 1M × 30, righe/s | 254.969 → 265.379 | 169.329 → 177.923 | 301.551 |
| File principale, 1M × 30 | 354,984 → 354,984 MiB | 743,922 → 743,922 MiB | 89,723 MiB |
| Picco RSS, 1M × 30 | 13,469 → 14,656 MiB | 14,375 → 15,484 MiB | 11,859 MiB |
| COUNT ripetuto, 1M × 30 | 0,958 → 1,000 µs | 1,250 → 1,167 µs | 23,443 ms |
| Ricerca puntuale ripetuta, 1M × 30 | 2,917 → 2,292 µs | 2,625 → 2,375 µs | 20,125 µs |
| Scansione completa, 100.000 righe | 25,060 → 17,990 ms | 26,777 → 19,552 ms | 10,931 ms |
| Ordinamento non indicizzato, 100.000 righe | 41,207 → 34,679 ms | 42,421 → 35,580 ms | 34,052 ms |
| JOIN raggruppato, 100.000 righe | 121,167 → 62,915 ms | 121,893 → 66,114 ms | 23,580 ms |
| ROW_NUMBER 128 righe | 102,500 → 102,958 µs | 137,542 → 134,542 µs | 120,333 µs |
| Recupero processo, 10.000 righe | 7,689 → 7,543 ms | 7,628 → 7,658 ms | 10,628 ms |
| Caricamento TEXT, 17 GiB | 134,546 → 141,232 s | 297,195 → 306,201 s | 113,573 s |
| Scansione TEXT, 17 GiB | 83,018 → 85,281 s | 86,802 → 78,927 s | 16,289 s |
| CPU processo TEXT, 17 GiB | 92,531 → 82,943 s | 164,240 → 146,463 s | 99,176 s |
| Energia attribuita TEXT, 17 GiB | 76,743 → 65,242 J | 133,083 → 110,907 J | 121,459 J |
| Picco RSS TEXT, 17 GiB | 52,734 → 55,703 MiB | 53,672 → 56,469 MiB | 46,625 MiB |

A otto lettori il throughput aumenta 9,70 e 14,21 volte; l'occupazione
CPU passa dal 107% al 728% e dal 104% al 737%. Il P99 di completamento
in delta aumenta da 37,584 a 79,875 µs e quello consolidato da 66,167 a
85,458 µs (riferimento 85,250 µs). La memoria cresce in proporzione alle
corsie e resta limitata. Il carico misto mostra ancora attesa dietro il
writer: le scritture/s rimangono circa 59–60 contro 251. Ogni commit nativo
include l'applicazione sul main file e il ritiro durevole del WAL; il
riferimento effettua il checkpoint a fine carico, incluso nel throughput
riportato. Le singole latenze misurano il rispettivo confine di ack.

Il commit e checkpoint al milione diminuiscono del 15,1% e 12,4%, con
estensione identica del file e traffico di scrittura pressoché invariato.
Il rapporto residuo rispetto alla durata del riferimento è circa 8,3.
Il primo SUM filtrato e la riapertura restano più lenti. La prima ricerca
puntuale consolidata mostra aumenti fra i rapporti appaiati mediani
(1,224, 1,205 e 1,187 su 1.000, 10.000 e 1.000.000 righe); la copia delle
immagini appena ammesse è un costo della nuova cache. Le ripetute
rimangono rapide. Le variazioni e ogni percentile completo sono nel CSV.

Il test da 17 GiB supera la RAM fisica e verifica 139.264 valori in 544
partizioni per ciascun braccio. Ogni istanza ha residenza limitata e
verifica tutti i byte, con filesystem cache gestita dal sistema operativo.
È un'unica coppia a tale scala. Il delta osserva un aumento del 4,1% del
tempo totale e del 2,7% della scansione; il consolidato migliora la scansione
del 9,1% e aumenta il tempo di caricamento del 3,0%. Il contatore CPU del
processo diminuisce del 10,4% e 10,8%, l'energia del 15,0% e 16,7%.
Al controllo da 32 MiB i tempi di scansione si riducono in entrambi i
layout. Il traffico e la dimensione fisica del main file rimangono divari
strutturali. Contatori I/O ed energia sono attribuiti al processo; il test
non qualifica perdita di alimentazione o capacità di una singola relazione
di 17 GiB.

## Priorità residue

La valutazione di progetto identifica la separazione fra autorità del writer
e ammissione delle letture immutabili durante il trasporto durevole, un
anello ridondante di anchor con contratto versionato e un WAL durevole
multigenerazione con checkpoint limitato. Sono candidati per specifica e
qualificazione separata. Il packing di segmenti compressi, le directory
compatte per intervalli densi e il riuso scalabile delle pagine mirano al
traffico e all'estensione. Rimangono i costi della prima scansione, dei
JOIN con chiavi generiche o aggregate e dei lookup freddi. Il prossimo
controllo deve conservare l'ammissione completa, le quote originali,
l'ordine del primo errore e tutte le garanzie di recovery.

## Verifiche integrate

I 112 test Release e i 112 test ASan/UBSan sono passati sul sorgente
produttivo misurato. L'analisi statica iniziale ha segnalato una
variabile `constexpr` locale nella fixture concorrente, usata soltanto
tramite il valore costante nella lambda. La fixture finale sostituisce
la variabile con lo stesso testo SQL direttamente nella chiamata.
Input, oracoli e asserzioni del test rimangono identici. Tutti i target
nativi abilitati dell'analisi statica sono passati tra l'analisi iniziale
e il completamento con la fixture corretta; anche la fixture Debug
finale passa. Le due patch permettono di ricostruire gli stati di verifica.

Il profilo ThreadSanitizer ha 34 casi nell'inventario. I primi 32 sono
passati nella selezione che esclude ranking e grouping, quindi entrambi
questi casi sono passati separatamente entro 60 s (47,10 e 46,68 s),
insieme alla ripetizione del database pubblico con la fixture finale.
Il controllo del formato è passato in entrambe le sessioni. Nessun
sorgente produttivo è cambiato dopo la campagna Release. Il gate
prestazionale protetto esige macOS 26B131, mentre il Mac misurato usa
26C62; l'ammissione rimane inconcludente. La verifica locale e le
qualificazioni formale e di perdita di alimentazione restano distinte.
