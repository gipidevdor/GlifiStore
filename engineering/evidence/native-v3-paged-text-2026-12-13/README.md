# Finestre private e operazioni puntuali TEXT in V3

I file temporanei delle transazioni V3 trasferiscono le righe identificate
tramite una finestra di scrittura e una di lettura da 16 KiB. I frame
mantengono il checksum e la posizione logica, anche quando il ripristino
riutilizza lo spazio di un trasferimento parziale. Le righe più grandi di
una finestra sono trasferite direttamente.

Su chiavi primarie TEXT singole, la ricerca di una corrispondenza usa
l'indice V3 quando il binding dimostra il costo fisso del confronto. Il
percorso di assenza verifica la directory. Un UPDATE puntuale su un campo
inline diverso dalla chiave conserva l'indice, il RowId e le posizioni
delle righe vicine. I record con overflow seguono la scrittura generale.

[Implementazione](https://github.com/gipidevdor/GlifiStore/commit/782c82c51a7a1fa183631d524bb75c9134fb507e)
· [Finestre e ripristino](../../../docs/spec/models/v3-private-append-checkpoint.md)
· [Lettura indicizzata](../../../docs/spec/models/v3-paged-select-execution.md)
· [Aggiornamento](../../../docs/spec/models/v3-streamed-table-replacement.md)

Le prove mirate coprono un frame attraversato da due finestre, il
ripristino dopo un trasferimento parziale, una corrispondenza TEXT a
freddo, la precedenza dei diagnostici, i valori con byte zero e il
mantenimento dei riferimenti durante l'UPDATE. La riapertura conferma
i valori pubblicati.

## Verifica nativa

Sono passati 89 test Release, 86 test con AddressSanitizer e
UndefinedBehaviorSanitizer, 24 test con ThreadSanitizer e la verifica
del pacchetto C++ installato.
[Release](release-tests.log) · [Sanitizer](verify-tests.log)
· [ThreadSanitizer](races-tests.log) · [Pacchetto](verify-consumer.log)
· [Ambiente](environment.log)

Sono passate l'analisi statica di tutti i target abilitati, la
formattazione e la generazione Doxygen.
[Analisi](analyze-build.log) · [Formattazione](format-check.log)
· [Documentazione](doxygen.log)

La prova di capacità ha confermato 1.000.000 di righe e 30 colonne
prima e dopo il consolidamento, con gli stessi oracoli dopo il rollback
e la riapertura. La riga successiva è stata rifiutata in entrambi i
layout. [Oracoli e occupazione](capacity.log)

## Confronto diagnostico Release

Il riferimento per queste misure è la precedente revisione V3
[`8ba430e`](https://github.com/gipidevdor/GlifiStore/commit/8ba430eb2cc390a59dcc2bc2d8d46da7bcf9beae).
Ogni coppia alterna l'ordine di due processi nativi con fixture nuove
e oracoli esatti. Le scritture usano sette coppie a 100.000 righe e
cinque a 256 righe. Le durate includono la pubblicazione.

| Chiave e righe | INSERT prima → ora | UPDATE prima → ora | DELETE prima → ora | Picco RSS prima → ora |
| --- | ---: | ---: | ---: | ---: |
| TEXT singola, 100.000 | 760,70 → 133,55 ms | 779,03 → 75,25 ms | 780,81 → 154,17 ms | 24,17 → 24,36 MiB |
| TEXT composta, 100.000 | 625,07 → 135,77 ms | 634,41 → 152,35 ms | 635,31 → 155,65 ms | 28,48 → 28,52 MiB |
| TEXT singola, 256 | 19,12 → 16,19 ms | 19,06 → 15,93 ms | 19,94 → 16,97 ms | 7,33 → 7,28 MiB |

In tre coppie, la mediana della ricerca TEXT con corrispondenza su
100.000 righe passa da 21,10 ms a 71,25 µs. Ogni processo verifica il
risultato esatto per tutte le 1.024 ripetizioni. Il confronto usa un
profilo diagnostico V3 mirato. La sonda RSS storica richiede il codec
precedente.

[Misure appaiate](https://github.com/gipidevdor/GlifiStore/blob/d939b8f53f7ac27f96dacf061f95ae361f2e1c5e/engineering/evidence/native-v3-paged-text-2026-12-13/paired-trials.jsonl) · [Mediane e impronte](https://github.com/gipidevdor/GlifiStore/blob/d939b8f53f7ac27f96dacf061f95ae361f2e1c5e/engineering/evidence/native-v3-paged-text-2026-12-13/benchmark-summary.json)
· [Riproduzione](commands.txt) · [Sorgenti verificati](SOURCE_SHA256SUMS)
· [Evidenze conservate](SHA256SUMS) · [Impronte originali](https://github.com/gipidevdor/GlifiStore/blob/d939b8f53f7ac27f96dacf061f95ae361f2e1c5e/engineering/evidence/native-v3-paged-text-2026-12-13/SHA256SUMS)
