# Revisione V3 di scrittura, riapertura, consolidamento e join

Baseline `89f8ddea58384963805b9d1832d886095faa1375`. Misure native Release
su Apple M4 arm64, 16 GiB, APFS interno e Apple Clang 21.0.0. La campagna
usa i manifesti del sorgente e alterna l’ordine dei processi accoppiati.
[Sorgente precedente](PRIOR_SOURCE_SHA256SUMS) ·
[Sorgente del candidato](SOURCE_SHA256SUMS) ·
[Riproduzione](commands.txt)

## JOIN indipendente su una chiave BIGINT

Mediane di cinque coppie con un partecipante, tabelle in memoria e due
colonne BIGINT per lato. Il tempo a caldo esclude la preparazione delle
tabelle. Il conteggio emette una cella. La seconda query materializza il
join e calcola una somma sulle coppie.

| Righe per input | COUNT a caldo, prima → dopo | Join con somma a caldo, prima → dopo |
| ---: | ---: | ---: |
| 65 | 31,00 → 8,96 µs | 33,63 → 11,00 µs |
| 10.000 | 7,94 → 0,85 ms | 8,29 → 1,47 ms |
| 100.000 | 115,84 → 9,89 ms | 110,00 → 17,60 ms |

A 100.000 righe il picco RSS del processo passa da 10,19 a 10,91 MiB
nel conteggio e da 14,30 a 14,27 MiB nel join con somma. La memoria
ausiliaria aggiunta dal percorso specializzato è limitata a otto byte
per riga del lato destro. Le prove a 32 e 64 righe esercitano il percorso
ordinario e presentano oscillazioni. Le misure di questa sezione isolano
il nuovo esecutore, collegato alle librerie Release della baseline.

Ogni coppia controlla i risultati esatti. A 100.000 righe controlla
anche gli errori concorrenti dovuti a limiti di lavoro e righe. I test
nativi verificano anche estremi con segno, NULL, duplicati e ordine del
FULL JOIN su righe, tabelle consolidate e layout misti.
[Risultati grezzi archiviati](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/join/signed-join.csv) ·
[Mediane e rapporti archiviati](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/join/signed-join-summary.csv) ·
[Impronte del probe](join/run.sha256)

## Equivalenza del file e ordine dei controlli

Il writer codifica ogni record inline BIGINT in uno scratch da 16.276
byte. L’oracolo nativo ha confrontato il file completo su 3.527 righe con
2.844 chiavi, overflow e RowId sparsi, e su 735 righe ibride con 179
consolidate. I file e i WAL sono identici byte per byte per entrambi i
carichi. L’oracolo ibrido rilegge e confronta tutte le celle SQL.
[Risultati dell’oracolo](writer/oracle.log) ·
[Modello della scrittura](../../../docs/spec/models/v3-row-record-scratch.md)

La riapertura prova il decoder BIGINT direttamente negli slot delta
privati o nella tessera di consolidamento. Il caso malformato attraversa
la soglia di un blocco e verifica il primo errore anche in presenza di
un errore successivo di localizzazione. Il consolidamento raggruppa
colonne adiacenti nello stesso job e riusa i blocchi di input tra le
colonne del gruppo. Apple Clang mostra vettorizzazione a due elementi
nella copia e nella riduzione dei blocchi.
[Modello della riapertura](../../../docs/spec/models/v3-packed-sql-recovery.md) ·
[Modello del consolidamento](../../../docs/spec/models/packed-consolidation-tiles.md) ·
[Rapporto del compilatore](consolidation-vectorization.log)

## Caricamento e riapertura con e senza consolidamento

Mediane di cinque processi per variante e configurazione. Il commit include
il ritiro del WAL. La fase di consolidamento include la preparazione privata
delle colonne e la pubblicazione. Il picco RSS copre l’intero processo.
Le frecce indicano la baseline e il candidato.

| Righe × colonne | Motore e layout | Commit, ms | Consolidamento, ms | Riapertura, ms | Picco RSS, MiB |
| --- | --- | ---: | ---: | ---: | ---: |
| 10.000 × 30 | V3 delta | 26,29 → 26,01 | — | 5,64 → 4,50 | 13,81 → 13,69 |
| 10.000 × 30 | V3 consolidato | 25,50 → 25,52 | 19,20 → 16,82 | 3,40 → 3,43 | 15,42 → 15,34 |
| 10.000 × 30 | Riferimento SQL | 15,14 | — | 1,46 | 8,64 |
| 100.000 × 30 | V3 delta | 104,04 → 92,15 | — | 59,16 → 42,87 | 68,28 → 68,14 |
| 100.000 × 30 | V3 consolidato | 112,05 → 112,72 | 39,35 → 24,59 | 39,66 → 37,15 | 90,58 → 90,50 |
| 100.000 × 30 | Riferimento SQL | 56,76 | — | 1,38 | 13,33 |
| 1.000.000 × 30 | V3 delta | 880,09 → 813,59 | — | 460,19 → 444,96 | 612,11 → 611,94 |
| 1.000.000 × 30 | V3 consolidato | 830,51 → 773,65 | 232,33 → 97,27 | 371,79 → 316,37 | 840,67 → 840,58 |
| 1.000.000 × 30 | Riferimento SQL | 169,13 | — | 1,47 | 11,67 |

Le soglie di ammissione sono verificate a 4.095 e 4.096 righe. Nella
serie predefinita, la mediana del consolidamento a 4.096 righe passa da
16,62 a 17,08 ms. Il punto di soglia include un costo fisso di commit
visibile rispetto alla durata totale.

| Controllo seriale, 30 colonne | Consolidamento prima → dopo, ms |
| ---: | ---: |
| 4.096 | 20,54 → 20,23 |
| 100.000 | 158,53 → 43,02 |
| 1.000.000 | 948,68 → 283,30 |

Tutti i 113 processi della prova larga verificano risultati, contatori
e impronte attesi. I due sorgenti producono la stessa lunghezza logica
del file. Sul milione consolidato la mediana della riapertura scende da
371,79 a 316,37 ms. Tre rapporti appaiati su cinque sono
sfavorevoli, quindi l’entità del vantaggio resta incerta.

Il commit sul milione costa da 4,6 a 4,8 volte il tempo del riferimento
SQL. Il file V3 occupa circa 355 MiB contro 89,72 MiB e il suo catalogo
SQL residente determina gran parte della riapertura e della memoria.
Il riferimento carica le pagine a richiesta. Reclamazione e durabilità
dopo perdita fisica di alimentazione restano aperte.

- [Mediane e intervalli di tempi, RSS e dimensioni archiviati](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/summary.csv)
- [Osservazioni grezze archiviate, inclusi UPDATE e rollback](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/raw.jsonl.gz)
- [Host, toolchain e impronte degli eseguibili](environment.json)

## SUM con filtro

La prova isolata sostituisce solo l’oggetto dell’esecutore. Ogni processo
controlla il risultato esatto su cinque esecuzioni di riscaldamento e
quaranta esecuzioni misurate. A 100.000 righe consolidate la mediana sale da
8,88 a 31,38 µs. Una coppia rimane pari e due peggiorano. In delta a quella
scala tutte e tre le coppie peggiorano, con mediana da 181 a 205 µs.
Sul milione con partecipanti predefiniti i rapporti sono discordi in
entrambi i layout. Con un partecipante i rapporti superano la baseline
dal 2 al 5% sul consolidato e dal 5 al 10% in delta. Il sorgente
dell’aggregato è identico nei due eseguibili. I mnemonici del percorso
parallelo e della ripresa scalare coincidono. Le posizioni delle
funzioni nel binario differiscono e la causa della variazione resta
da isolare.
[Campioni SUM archiviati](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/diagnostic/filtered-sum.csv) ·
[Mediane e rapporti archiviati](https://github.com/gipidevdor/GlifiStore/blob/3bb1ebd249dc6fc7af86a0f456d00e30e31cbeb1/engineering/evidence/native-v3-cross-paths-local-2026-12-12/diagnostic/summary.csv)
· [Confronto delle istruzioni](diagnostic/codegen.log)

Il profilo storico delle prestazioni si ferma all’impronta incompatibile
del benchmark RSS. Questa campagna misura i carichi V3 elencati con le
impostazioni e l’host registrati.
[Log della qualificazione](protected-profile.log)

## Verifica nativa

- 84 test Release, inclusi confronto e fault I/O. [Log](release-tests.log)
- 81 test ASan/UBSan e verifica del pacchetto installato. [Log dei test](verify-tests.log) · [Log del pacchetto](verify-consumer.log)
- 19 test ThreadSanitizer. [Log](races-tests.log)
- Controlli mirati su encoder, riapertura, consolidamento e join. [Log](focused-release.log)
- Generazione del sito locale e della documentazione Doxygen. [Log](pages.log)
- Analisi statica di tutti i target nativi abilitati, inclusi benchmark, adattatori Metal e harness fuzz. [Log](analyze-build.log) · [Versione](analyze-tool-version.log)

[Impronte del report e dei dati conservati](SHA256SUMS)
