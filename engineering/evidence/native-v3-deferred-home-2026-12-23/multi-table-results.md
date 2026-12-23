# Pubblicazione tra tabelle indipendenti e variazioni di cardinalità

Due tabelle di tre BIGINT, 32 UPDATE puntuali con chiavi distinte per tabella, 5 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I writer alternano tabella. Lo scenario stale inserisce in A e cancella in B una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
di entrambe le tabelle avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe/tabella | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Update/s prima del checkpoint | Update/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni UPDATE | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-ordinary | 10.847 | 12.797 | 89.12 | 89.11 | 0.001 | 11.77 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | prior-group-cow | 10.996 | 12.917 | 85.33 | 85.31 | 0.001 | 11.78 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.721 | 12.845 | 84.22 | 84.21 | 0.001 | 11.81 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 3.994 | 14.111 | 184.74 | 174.85 | 10.848 | 11.83 | 0 | 32 | 256.00 |
| 10000 | 1 | steady | reference | 3.969 | 4.113 | 257.85 | 251.35 | 4.079 | 7.23 | 0 | — | 128.78 |
| 10000 | 1 | stale | prior-ordinary | 11.120 | 12.146 | 29.27 | 29.27 | 0.001 | 12.03 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | prior-group-cow | 11.892 | 12.887 | 28.93 | 28.92 | 0.001 | 12.03 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 11.895 | 12.930 | 28.90 | 28.90 | 0.001 | 12.22 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 4.073 | 4.993 | 60.96 | 59.92 | 9.849 | 12.23 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.957 | 4.010 | 87.65 | 86.57 | 4.476 | 7.17 | 0 | — | 386.28 |
| 10000 | 8 | steady | prior-ordinary | 48.422 | 94.026 | 84.19 | 84.17 | 0.001 | 12.92 | 0 | 32 | 0.00 |
| 10000 | 8 | steady | prior-group-cow | 88.368 | 93.829 | 86.71 | 86.70 | 0.001 | 12.66 | 0 | 32 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 11.622 | 17.252 | 550.07 | 550.01 | 0.000 | 12.33 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 4.535 | 15.559 | 880.47 | 725.90 | 7.735 | 12.39 | 0 | 4 | 144.00 |
| 10000 | 8 | steady | reference | 19.781 | 4.097 | 241.95 | 235.21 | 3.779 | 7.91 | 0 | — | 128.78 |
| 10000 | 8 | stale | prior-ordinary | 49.005 | 88.971 | 69.71 | 69.70 | 0.001 | 13.06 | 32 | 32 | 0.00 |
| 10000 | 8 | stale | prior-group-cow | 62.014 | 91.909 | 72.51 | 72.50 | 0.001 | 12.94 | 32 | 31 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 12.014 | 12.067 | 223.46 | 223.38 | 0.001 | 13.28 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 5.072 | 15.976 | 389.23 | 347.87 | 10.698 | 12.66 | 0 | 4 | 192.00 |
| 10000 | 8 | stale | reference | 16.019 | 4.010 | 205.64 | 197.04 | 4.704 | 7.89 | 0 | — | 160.97 |
| 100000 | 1 | steady | prior-ordinary | 10.807 | 11.845 | 82.22 | 82.22 | 0.001 | 14.34 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | prior-group-cow | 11.010 | 16.093 | 75.82 | 75.82 | 0.001 | 14.34 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.027 | 11.937 | 77.46 | 77.45 | 0.001 | 14.38 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.038 | 15.889 | 146.69 | 139.74 | 10.849 | 14.22 | 0 | 32 | 256.00 |
| 100000 | 1 | steady | reference | 3.994 | 4.045 | 244.50 | 236.97 | 4.147 | 9.28 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-ordinary | 11.931 | 12.999 | 27.82 | 27.82 | 0.001 | 14.66 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | prior-group-cow | 11.914 | 13.008 | 27.82 | 27.82 | 0.001 | 14.61 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 11.973 | 13.001 | 27.14 | 27.14 | 0.001 | 14.83 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.811 | 5.034 | 53.57 | 52.62 | 10.826 | 14.84 | 0 | 32 | 256.00 |
| 100000 | 1 | stale | reference | 3.966 | 4.023 | 87.44 | 85.92 | 5.447 | 9.30 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-ordinary | 49.952 | 93.263 | 78.03 | 78.02 | 0.001 | 15.53 | 0 | 32 | 0.00 |
| 100000 | 8 | steady | prior-group-cow | 90.442 | 98.055 | 76.50 | 76.49 | 0.001 | 15.20 | 0 | 32 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 11.717 | 16.155 | 328.10 | 328.06 | 0.000 | 15.02 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.546 | 15.637 | 410.87 | 377.98 | 6.790 | 15.00 | 0 | 4 | 144.00 |
| 100000 | 8 | steady | reference | 18.820 | 4.028 | 258.41 | 248.72 | 3.883 | 9.97 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-ordinary | 49.015 | 95.973 | 62.23 | 62.22 | 0.001 | 15.69 | 32 | 32 | 0.00 |
| 100000 | 8 | stale | prior-group-cow | 66.015 | 91.992 | 65.96 | 65.95 | 0.001 | 15.66 | 32 | 31 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 12.117 | 13.905 | 170.89 | 170.86 | 0.000 | 15.39 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 5.917 | 15.170 | 261.57 | 240.38 | 10.786 | 15.28 | 0 | 4 | 192.00 |
| 100000 | 8 | stale | reference | 15.961 | 4.000 | 209.32 | 204.08 | 3.920 | 9.95 | 0 | — | 169.02 |

Le generazioni UPDATE escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
dei soli UPDATE comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/UPDATE dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.
