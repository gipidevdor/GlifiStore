## Diagnostica del caricamento delta da 1 GiB

Quattro coppie aggiuntive, alternando precedente e candidato, sul medesimo ingresso e sullo stesso confine Release. Il singolo risultato della matrice generale resta conservato.

| Indicatore | Mediana precedente | Mediana candidata | Rapporto appaiato candidato/precedente | Intervallo |
| --- | ---: | ---: | ---: | ---: |
| Inserimento (ms) | 886.326 | 888.932 | 1.002 | 0.998–1.013 |
| Commit e checkpoint (ms) | 4814.515 | 4244.526 | 0.993 | 0.710–1.005 |
| Caricamento totale (ms) | 6450.991 | 5872.714 | 0.997 | 0.789–1.008 |
| Scansione (ms) | 383.906 | 404.305 | 1.026 | 0.980–1.182 |
| CPU totale (ms) | 3413.820 | 3416.999 | 1.002 | 0.993–1.009 |
| Scritture (MiB) | 4493.750 | 4493.750 | 1.000 | 1.000–1.000 |
| Picco RSS (MiB) | 56.531 | 56.539 | 1.002 | 0.997–1.004 |

Il rapporto appaiato del caricamento totale è 0,997; le scritture attribuite sono identiche in tutte le coppie. La variazione del singolo risultato da 4,366 a 7,410 s non si è riprodotta sistematicamente nelle quattro coppie diagnostiche. La qualifica protetta e le cause della variabilità di sincronizzazione restano aperte.

[Dati e statistiche](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-summary.csv) · [Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/large-diagnostic-raw.jsonl) · [Comandi](large-diagnostic-commands.jsonl).
