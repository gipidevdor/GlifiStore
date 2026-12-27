# Revisione critica degli algoritmi V3

Baseline pubblicata `9f53a2d284f6dd60db5d911b4b5f6c9a29647252`.
Misure native Release su Apple M4 arm64, 16 GiB, macOS 27.2.1 (26B131)
e APFS interno. I due manifesti identificano i sorgenti compilati.

## Risultati

Mediane a 1.000.000 righe e 30 colonne. Le frecce indicano
baseline e revisione.

| Misura | V3 delta | V3 consolidato | Riferimento |
| --- | ---: | ---: | ---: |
| UPDATE e rollback, ms | 0,022 → 0,024 | 252,19 → 1,18 | 0,023 |
| Commit con ritiro del WAL, ms | 617,03 → 607,33 | 610,07 → 607,04 | 126,77 |
| Riapertura, ms | 383,97 → 338,86 | 304,47 → 268,93 | 1,10 |
| Picco RSS, MiB | 734,08 → 688,33 | 963,36 → 916,88 | 11,55 |
| File, MiB | 354,98 | 355,05 | 89,72 |

Il rollback del consolidato scende anche da 2,72 ms a 16 µs su
10.000 righe e da 18,45 ms a 129 µs su 100.000. Sul delta da 100.000
righe la mediana del commit sale da 74,90 a 76,66 ms, con intervalli
osservati sovrapposti. La serie separata dell'UPDATE durevole su
100.000 righe e due colonne misura 15,88 → 15,85 ms per V3 e
11,93 ms per il riferimento nella serie rivista. Queste osservazioni
indicano un miglioramento di rollback, riapertura e memoria
nei casi indicati. Il costo di commit resta vicino alla baseline.

Tra le letture a caldo sul consolidato da un milione di righe, la
ricerca puntuale misura 1,46 → 1,71 µs e la somma filtrata
82,21 → 91,54 µs. Le mediane descrivono le due varianti integrate.
Il costo dei singoli cambiamenti su queste letture resta da isolare.

## Riscontri

- Il commit sparse di `DELETE` usava il budget generico di 16.384
  richieste. Con 128 nomi da 1 MiB e un prefisso comune, le sole coppie
  adiacenti possono richiedere 16.510 letture. Ora i due percorsi SQL
  sparse adottano lo stesso limite dimostrato di 65.536. Il test esercita
  il rifiuto del lettore generico in una fixture valida e verifica la
  cancellazione, il resto del catalogo e il risultato dopo la riapertura.
  [Modello di ammissione](../../../docs/spec/models/v3-primary-row-erasure.md#point-read-admission-under-the-sql-writer)
- Prima della revisione l'UPDATE puntuale trasformava l'intero
  consolidato in righe. Ora un UPDATE ammesso su chiave BIGINT ordinata
  copia le sole colonne assegnate, conserva il prefisso consolidato e
  ne ricalcola i riepiloghi. Il costo di copia passa da O(N × C) a
  O(C + N × W), con W colonne scritte. Il commit durevole può riusare
  indice e schema, pubblicando il record e i suoi antenati. I test
  coprono assegnazioni incrociate, errori di allocazione, rollback,
  lettori già aperti, scritture disgiunte e riapertura esatta.
  [Modello consolidato](../../../docs/spec/models/consolidated-bigint-point-update.md)
- La directory V3 viene prodotta una foglia alla volta da intervalli di
  pagine e slot già emessi. L'area temporanea dei riferimenti di riga passa da
  O(R) voci per R righe a O(U) descrittori per U intervalli, oltre a una
  foglia e ai separatori già necessari. Ordinamento e indirizzi della
  directory restano deterministici, anche con lacune nelle identità e
  pagine di overflow. Un database con 2.106 righe e 58 pagine è
  risultato identico byte per byte, con WAL vuoto in entrambe le versioni.
  [Modello di costruzione della directory](../../../docs/spec/models/v3-row-directory-packing.md) · [Oracolo dei byte](directory-oracle/byte-equivalence.log)
- Durante il recupero le chiavi BIGINT già ammesse si confrontano
  direttamente con la riga tipizzata. L'oracolo resta l'uguaglianza
  esatta, con lo stesso ordine di visita e gli stessi contatori.
  [Modello di recupero](../../../docs/spec/models/v3-sql-catalog-recovery.md#inline-bigint-index-witnesses)
- La verifica del JOIN indicizzato e di LATERAL ha individuato un
  limite errato nella specifica. Il limite di 100.000 si applica al
  risultato, mentre la sorgente ammessa può raggiungere un milione di
  righe. Il modello ora esplicita il costo degli ordini trattenuti e
  dei livelli di valutazione ancora attivi.
  [Modello LATERAL](../../../docs/spec/models/sql-lateral.md)

## Metodo di confronto

Cinque processi per combinazione a 10.000, 100.000 e 1.000.000 righe,
30 colonne, con ordine alternato. Entrambe le versioni V3 eseguono
tutte le sei query, incluso il self-join, con e senza consolidamento.
L'oracolo indipendente verifica numero, ordine e digest delle righe
restituite. Il confronto include il ritiro del WAL. La cache del
filesystem resta sotto il controllo del sistema operativo. Il picco
RSS vale per l'intero processo. La serie separata di UPDATE su 100.000
righe usa sette campioni per motore e variante.

Il profilo prestazionale storico si ferma all'impronta del benchmark
RSS della codifica snapshot rimossa. [Log dell'ammissione](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-critical-review-local-2026-12-12/protected-profile.log)

## Verifica nativa

- 84 test Release. [Log](release-tests.log)
- 81 test ASan/UBSan e verifica del pacchetto installato. [Log dei test](verify-tests.log) · [Log del pacchetto](verify-consumer.log)
- 19 test ThreadSanitizer, incluso il limite dei nomi nel catalogo. [Log](races-tests.log)
- Analisi statica di tutti i target abilitati. La prima esecuzione
  ha segnalato una costante locale nel test di allocazione. La forma
  con il letterale direttamente nella chiamata passa l'analisi e i
  sei test mirati successivi. [Diagnostica iniziale](analyze-test-diagnostic.log) · [Log finale](analyze-build.log)

## Divari ancora aperti

L'apertura SQL ricostruisce il catalogo residente e deve visitare
valori e vincoli. Per una tabella con prefisso consolidato la riserva
dei buffer può precedere la verifica di tutti i locator. Il limite
corrente di 30 milioni di BIGINT consente fino a circa 229 MiB di
celle native private già in questa fase. La pubblicazione del catalogo
richiede comunque l'ammissione completa.

La dimensione su disco dipende da record, slot, directory e indice.
La compressione e una geometria più compatta richiedono un contratto di
codifica con oracoli propri. La reclamazione delle pagine resta aperta.
Un UPDATE consolidato conserva array contigui per le scansioni e paga
ancora una copia per ogni colonna modificata. L'esecuzione SQL su
pagine caricate a richiesta, la reclamazione con snapshot attivi e la
durabilità a interruzione fisica dell'alimentazione hanno obblighi
ancora aperti.

## Riproduzione

Serie storica. I dati grezzi e il riepilogo sono archiviati nella revisione pubblicata.

- [Sorgenti della baseline](PRIOR_SOURCE_SHA256SUMS)
- [Sorgenti della revisione](SOURCE_SHA256SUMS)
- [Comandi](commands.txt)
- [Campioni misurati](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-critical-review-local-2026-12-12/raw.jsonl.gz)
- [Riepilogo](https://github.com/gipidevdor/GlifiStore/blob/89f8ddea58384963805b9d1832d886095faa1375/engineering/evidence/native-v3-critical-review-local-2026-12-12/summary.csv)
- [Ambiente e impronte degli eseguibili](environment.json)
- [Impronte del report e delle evidenze](SHA256SUMS)
