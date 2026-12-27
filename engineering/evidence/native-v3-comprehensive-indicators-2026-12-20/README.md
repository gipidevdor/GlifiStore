# Indicatori prestazionali nativi estesi V3

Evidenza `GFS-EVID-NATIVE-V3-COMPREHENSIVE-20261220`.
Campagna Release del 20 dicembre 2026 su Apple M4 arm64, 10 processori
logici, 16 GiB RAM, macOS 27.3 (26C62), APFS e Apple Clang 21.0.0.
Il [manifesto dei sorgenti](candidate-source-sha256.txt) identifica 202 file
del checkout, a partire dalla revisione `fce64eb7ba4523cd34c449bf822648e84b7565f8`.
Il suo SHA-256 è `6fd89696d2a8e706c59dd9ea2cb71380261957d16efb8247d9d0d5b13c220a07`.
La [patch misurata](candidate-source.patch.gz) ricostruisce i file modificati e
aggiunti rispetto a quella revisione. L'implementazione produttiva del motore
è invariata; il cambiamento estende la strumentazione e i carichi di confronto.

## Rapporto e validazione

Le misure appartengono alla campagna storica. I due file originali delle
osservazioni e delle statistiche sono conservati nel commit pubblicato `93773cc7d82d485f4101a90e3c3742e0a5db51c7`.
Entrambi coincidono byte per byte con le impronte originali e con il commit
immutabile. I dati grezzi e il CSV sono stati rimossi dal checkout corrente.
[Manifesto di integrità originale](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/SHA256SUMS).

- [Rapporto completo, con sintesi e tabelle per profilo](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/results.md).
- [Riepiloghi CSV (4.991 righe)](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/summary.csv) e [213 osservazioni grezze](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/raw.jsonl.gz).
- [Piano e identità binarie](environment.json), [comandi](commands.jsonl),
  [esito](outcome.json) e [validazione offline](validator.log).
- [Release 112 test](release-tests.log) e [smoke 24 osservazioni](smoke-outcome.json).
- [ASan/UBSan 26 test mirati](asan-tests.log) e
  [ThreadSanitizer 34 test integrati di concorrenza](tsan-tests.log).
- [Analisi statica di tutti i target nativi abilitati](analyze-build.log.gz),
  [controllo del formato](format.log) e [assurance](assurance.log).
- [Verifica della pubblicazione Doxygen nella sezione Performance](doxygen-publication.log),
  con il rapporto completo annidato, 1.867 righe di tabella renderizzate e
  collegamenti alle osservazioni conservate.

Tutte le 213 osservazioni passano gli oracoli, con 25 profili completi.
Il validatore indipendente riscontra i 202 file sorgenti, quattro digest
binari e tutte le 4.991 righe statistiche. Le durate sono riportate per
confine misurato e come mediane delle osservazioni indipendenti. La
popolazione sopra RAM comprende una prova per motore, 544 partizioni di
32 MiB e 139.264 valori TEXT per complessivi 17 GiB logici verificati.
Non qualifica la capacità di una singola relazione di quella dimensione.

## Divari misurati

| Carico | Delta | Consolidato | Riferimento |
| --- | ---: | ---: | ---: |
| Caricamento SQL, 1M × 30 | 2,851 s | 2,853 s | 3,212 s |
| Commit e checkpoint, 1M × 30 | 1,047 s | 1,064 s | 0,111 s |
| Righe durevoli/s, prima del consolidamento, 1M × 30 | 256.304 | 255.327 | 300.919 |
| COUNT dopo pubblicazione, 1M × 30 | 115,58 µs | 122,33 µs | 24,370 ms |
| UPDATE durevole P99, 1.000 righe e 100 tentativi | 23,825 ms | 22,769 ms | 15,957 ms |
| Scansione completa, 100.000 righe | 24,732 ms | 26,371 ms | 10,676 ms |
| Ordinamento non indicizzato completo, 100.000 righe | 4,394 s | 4,404 s | 33,945 ms |
| JOIN con aggregazione, 100.000 righe | 1,546 s | 1,544 s | 23,787 ms |
| ROW_NUMBER con finestra di 128 righe, 100.000 input | 382,06 ms | 386,99 ms | 0,126 ms |
| Lettura concorrente, 8 client, 10.000 righe, op/s | 28.516 | 16.912 | 302.558 |
| Misto, 8 client, scritture/s incluso checkpoint finale | 61,75 | 61,11 | 250,12 |
| Recupero dopo interruzione, 10.000 righe, tempo del padre | 7,457 ms | 7,328 ms | 9,636 ms |
| Scansione completa, payload 17 GiB (aperture e verifica incluse) | 82,892 s | 91,407 s | 16,110 s |
| Picco RSS, payload 17 GiB | 55,98 MiB | 82,23 MiB | 46,58 MiB |
| File principali, payload 17 GiB | 21,366 GiB | 42,666 GiB | 17,071 GiB |

La campagna espone ulteriori divari importanti nell'ordinamento generale,
nelle finestre di ranking, nel JOIN con aggregazione, negli accessi concorrenti
e nella scansione partizionata. I contatori di risorse per la scala al milione
misurano 5,897 e 12,240 byte in scrittura attribuiti al processo per byte SQL
BIGINT logico, contro 0,881 del riferimento. La mediana CPU totale del delta
è 4,221 s contro 5,107 s e l'energia attribuita 5,487 J contro 6,692 J.
Nei carichi concorrenti a otto client il delta osserva circa il 108% di CPU
contro il 618% del riferimento: la parallelizzazione effettiva del percorso
è un tema di indagine, da separare dalla latenza dei singoli completamenti.

Le operazioni di blocco e i byte sono attribuzioni del processo. La mediana
delle operazioni di blocco al milione è zero in tutti e tre i bracci; il
contatore non rappresenta una misura degli IOPS del dispositivo. L'energia
attribuita è disponibile sulla macchina misurata. Il tempo di riapertura
del recupero riguarda uno stato dopo perdita del processo; il WAL nativo
era già ritirato e il riferimento lascia frame prima della riapertura.
Non costituisce una prova di perdita di alimentazione. Le cache fisiche
rimangono sotto il controllo del sistema operativo.

Le statistiche P95/P99 usano popolazioni dichiarate e i limiti di numerosità
del [modello](../../../docs/spec/models/native-reference-campaign.md). I
protocolli OLTP e analitici della campagna coprono SQL comune con oracoli
esatti. Punteggi ufficiali di benchmark standardizzati, dati BLOB, traffico
fisico a livello dispositivo e durabilità fisica restano da qualificare.
Il gate prestazionale protetto esige macOS 26B131, mentre il Mac effettivo
esegue 26C62; la campagna è evidenza locale comparativa. L'ammissione
del gate è [inconcludente per la configurazione host](protected-admission.log).

## Riproduzione

Configurare il profilo Release con la libreria di riferimento e la formattazione
vincolate. Si veda [la procedura](../../../docs/development/reference-comparison.md#comprehensive-native-indicators)
e il [manifesto di ambiente](environment.json). Verificare la disponibilità
di spazio prima di eseguire il carico da 17 GiB.

```sh
python3 -B engineering/reference_campaign.py --build build --scratch "$SCRATCH" \
  --output "$OUTPUT" --mode full --large-mib 17408
python3 -B engineering/validate_reference_campaign.py "$OUTPUT" --build build
python3 -B engineering/reference_campaign_report.py "$OUTPUT"
```

I dati temporanei di tutte le osservazioni sono rimossi dal driver. La
campagna non conserva database di prova o copie di eseguibili. Il
[registro di pulizia](cleanup.log) quantifica gli artefatti rimossi. Il
[registro di pubblicazione precedente](retention-publish.log) conserva la
verifica della pulizia svolta allora. Il [registro delle campagne](../../benchmark-retention.json)
identifica le due campagne accettate più recenti.
