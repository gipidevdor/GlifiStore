# Storage V3 e confronto nativo con il riferimento SQL

Misure Release su Apple M4 arm64, 16 GiB, macOS 27.2.1 (26B131), Apple
Clang 21.0.0 e APFS interno. La baseline riproduce i sorgenti della
[campagna precedente](../native-v3-reference-local-2026-12-12/README.md).

## Risultati

Mediane di commit, riapertura e picco RSS. Ogni freccia va dalla baseline
V3 alla versione aggiornata.

| Righe × colonne | Layout | Commit e ritiro WAL, ms | Riapertura, ms | Picco RSS, MiB |
| --- | --- | ---: | ---: | ---: |
| 10.000 × 30 | V3 delta | 28,51 → 23,35 | 9,99 → 3,35 | 18,70 → 14,80 |
| 10.000 × 30 | V3 consolidato | 27,87 → 23,99 | 12,06 → 3,09 | 21,53 → 15,98 |
| 10.000 × 30 | Riferimento | 13,29 | 0,72 | 8,48 |
| 100.000 × 30 | V3 delta | 124,61 → 76,61 | 104,42 → 38,63 | 144,27 → 80,41 |
| 100.000 × 30 | V3 consolidato | 125,96 → 77,80 | 113,34 → 26,61 | 167,20 → 103,28 |
| 100.000 × 30 | Riferimento | 33,44 | 0,87 | 11,39 |
| 1.000.000 × 30 | V3 delta | 948,27 → 606,32 | 1.034,30 → 384,91 | 1.245,86 → 734,02 |
| 1.000.000 × 30 | V3 consolidato | 924,58 → 608,16 | 1.176,58 → 305,70 | 1.475,11 → 963,16 |
| 1.000.000 × 30 | Riferimento | 126,07 | 1,08 | 11,61 |

| UPDATE durevole su chiave | V3 baseline, ms | V3 aggiornato, ms | Riferimento nella serie aggiornata, ms |
| --- | ---: | ---: | ---: |
| 10.000 × 2 | 22,98 | 16,98 | 11,88 |
| 100.000 × 2 | 49,82 | 15,03 | 11,93 |

Sul milione di righe il caricamento prima del commit misura 2.385,09 ms
in delta, 2.386,67 ms nella serie con successivo consolidamento e
3.188,14 ms nel riferimento. Il consolidamento V3 aggiunge 148,44 ms.
Il self-join restituisce tutte le 16 righe attese nei sei processi V3
aggiuntivi. La prima esecuzione misura 64 µs in delta, 53 µs in
consolidato e 39 µs nel riferimento.

Letture a caldo su 1.000.000 × 30. Per ogni processo si prende la
mediana delle cinque ripetizioni, quindi la mediana tra processi.

| Query | V3 delta, µs | V3 consolidato, µs | Riferimento, µs |
| --- | ---: | ---: | ---: |
| Conteggio | 0,46 | 0,50 | 24.173 |
| Somma con filtro | 4.156 | 85,46 | 60.037 |
| Conteggio per gruppo | 24.455 | 579,38 | 213.876 |
| Ricerca per chiave | 1,46 | 1,46 | 21,62 |
| Intervallo di 128 righe | 65,67 | 59,71 | 136,04 |

## Limiti osservati

- Il commit con ritiro del WAL su un milione di righe richiede circa
  4,8 volte il tempo del riferimento sui due layout V3.
- Il file dopo il test occupa 354,98 MiB in delta, 355,05 MiB in
  consolidato e 89,72 MiB nel riferimento. La lunghezza logica V3 del
  carico misurato coincide con quella della baseline. Nel layout attuale
  record, slot, directory e indice occupano circa 349 MiB per un milione
  di righe anche prima di contare le pagine interne degli alberi e il
  riempimento delle pagine. Il recupero delle pagine obsolete resta un
  requisito aperto.
- La riapertura SQL V3 e il picco di memoria restano governati dalla
  materializzazione residente. Il riferimento apre senza leggere
  l'intera tabella. Nel caso consolidato, il picco del processo passa da
  circa 733 MiB a 963 MiB durante la costruzione delle colonne. Per
  mantenere gli snapshot, in quella fase convivono righe e colonne.
- La sequenza UPDATE e rollback sul milione di righe misura 257,74 ms
  per il consolidato, 26 µs per il delta e 23 µs nel riferimento.
  La mutazione del consolidato ricostruisce le righe private.

## Metodo

Cinque processi per variante e configurazione, con ordine alternato. Ogni
processo scrive una tabella con 30 colonne `BIGINT`, raggiunge la dimensione
prevista, chiude, riapre e verifica i risultati. La fase di commit include
il ritiro del WAL. Il riferimento usa WAL, `synchronous=FULL`, `fullfsync`
e sincronizzazione completa per il checkpoint. Le impostazioni e
l'identificatore di compilazione sono conservati nelle osservazioni grezze.

La cache del filesystem è gestita dal sistema operativo. Il picco RSS è
il massimo dell'intero processo, inclusi caricamento, commit ed eventuale
consolidamento. Il caricamento comprende le operazioni precedenti al
commit. La riapertura di GlifiStore ricostruisce le righe SQL, mentre il
riferimento carica le pagine su richiesta. Il consolidamento è misurato
a parte e il suo costo compare nei dati grezzi. L'ampiezza del file
descrive la sua lunghezza logica dopo il test.

Il confronto accoppiato a un milione di righe usa lo stesso insieme di
cinque query per entrambe le versioni V3 perché la baseline esauriva il
budget sul self-join. Tre processi aggiuntivi per layout verificano il
self-join integrale nella versione aggiornata. L'oracolo indipendente
controlla numero, ordine e digest delle righe restituite. Un secondo
carico usa sette campioni per motore e dimensione per confronto
dell'UPDATE durevole su chiave primaria, con verifica alla riapertura.

## Riproduzione

Serie storica. Le osservazioni e il riepilogo sono archiviati nella
revisione pubblicata originale.

- [Tempi, RSS e dimensioni, con minimo e massimo](https://github.com/gipidevdor/GlifiStore/blob/9f53a2d284f6dd60db5d911b4b5f6c9a29647252/engineering/evidence/native-v3-storage-gaps-local-2026-12-12/summary.csv)
- [Osservazioni grezze in JSON Lines compresso](https://github.com/gipidevdor/GlifiStore/blob/9f53a2d284f6dd60db5d911b4b5f6c9a29647252/engineering/evidence/native-v3-storage-gaps-local-2026-12-12/raw.jsonl.gz)
- [Sistema, toolchain e impronte degli eseguibili](environment.json)
- [Manifesto dei sorgenti misurati](SOURCE_SHA256SUMS)
- [Differenze dal sorgente della baseline](candidate-source.patch)
- [Comandi e procedura di verifica](commands.txt)
- [Impronte del report e dei dati conservati](SHA256SUMS)

## Verifica nativa

- 84 test Release, inclusi il confronto e i guasti di I/O. [Log](release-tests.log)
- 81 test ASan/UBSan e verifica del pacchetto installato. [Log dei test](verify-tests.log) · [Log del pacchetto](verify-consumer.log)
- 19 test ThreadSanitizer. [Log](races-tests.log)
- Analisi statica di tutti i target abilitati, inclusi benchmark,
  adattatori Metal e harness fuzz. [Log](analyze-build.log) · [Versione dello strumento](analyze-tool-version.log)

I risultati riguardano il carico sintetico, le configurazioni e l'host
misurati. Il profilo storico delle prestazioni si ferma al controllo
dell'impronta del benchmark RSS, che misurava la codifica snapshot
rimossa con V2. La durabilità dopo perdita fisica di alimentazione
resta aperta. [Log della qualificazione](https://github.com/gipidevdor/GlifiStore/blob/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae/engineering/evidence/native-v3-storage-gaps-local-2026-12-12/protected-profile.log)
