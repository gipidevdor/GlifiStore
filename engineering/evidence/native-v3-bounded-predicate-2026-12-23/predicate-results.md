# Pubblicazione tra tabelle indipendenti e variazioni di cardinalità

Due tabelle di tre BIGINT, 32 UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano tabella. Lo scenario stale inserisce in A e cancella in B una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
di entrambe le tabelle avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe/tabella | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Update/s prima del checkpoint | Update/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni UPDATE | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-group-cow | 10.810 | 12.873 | 85.33 | 85.32 | 0.001 | 12.02 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.766 | 12.645 | 83.79 | 83.79 | 0.002 | 11.94 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 4.756 | 13.904 | 175.85 | 165.06 | 10.886 | 11.89 | 0 | 32 | 256.00 |
| 10000 | 1 | steady | reference | 4.000 | 4.090 | 245.94 | 236.62 | 4.176 | 7.28 | 0 | — | 136.83 |
| 10000 | 1 | stale | prior-group-cow | 12.916 | 13.265 | 26.85 | 26.85 | 0.001 | 12.31 | 32 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 12.970 | 14.012 | 27.44 | 27.44 | 0.002 | 12.25 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 5.096 | 5.992 | 54.04 | 53.07 | 10.841 | 12.28 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.940 | 4.014 | 88.16 | 87.35 | 3.078 | 7.25 | 0 | — | 394.33 |
| 10000 | 8 | steady | prior-group-cow | 47.556 | 92.843 | 85.57 | 85.56 | 0.001 | 12.89 | 24 | 32 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 12.232 | 17.822 | 507.55 | 507.50 | 0.001 | 12.44 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 6.117 | 17.166 | 694.71 | 603.71 | 6.899 | 12.45 | 0 | 4 | 144.00 |
| 10000 | 8 | steady | reference | 28.871 | 4.038 | 270.61 | 262.41 | 3.691 | 7.92 | 0 | — | 136.83 |
| 10000 | 8 | stale | prior-group-cow | 48.973 | 94.936 | 66.79 | 66.78 | 0.001 | 13.06 | 32 | 32 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 15.097 | 16.099 | 202.32 | 202.27 | 0.001 | 12.62 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 8.957 | 20.078 | 319.48 | 290.83 | 9.862 | 12.72 | 0 | 4 | 192.00 |
| 10000 | 8 | stale | reference | 29.978 | 4.001 | 206.49 | 204.29 | 2.858 | 7.98 | 0 | — | 169.02 |
| 100000 | 1 | steady | prior-group-cow | 10.858 | 12.745 | 85.78 | 85.77 | 0.001 | 14.61 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.818 | 12.859 | 73.53 | 73.52 | 0.001 | 14.47 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.761 | 14.946 | 141.57 | 134.51 | 10.941 | 14.34 | 0 | 32 | 256.00 |
| 100000 | 1 | steady | reference | 3.916 | 4.029 | 258.77 | 250.11 | 5.067 | 9.31 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-group-cow | 11.149 | 13.021 | 30.44 | 30.43 | 0.001 | 14.94 | 32 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 13.001 | 14.009 | 26.19 | 26.19 | 0.001 | 14.88 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.877 | 6.001 | 59.38 | 58.20 | 10.898 | 14.80 | 0 | 32 | 256.00 |
| 100000 | 1 | stale | reference | 3.962 | 4.015 | 95.02 | 93.60 | 5.096 | 9.36 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-group-cow | 51.833 | 95.266 | 76.01 | 76.00 | 0.001 | 15.50 | 24 | 32 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 12.193 | 17.794 | 310.75 | 310.71 | 0.000 | 15.09 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.349 | 15.162 | 398.44 | 367.52 | 6.746 | 15.06 | 0 | 4 | 144.00 |
| 100000 | 8 | steady | reference | 29.856 | 4.024 | 260.06 | 254.43 | 4.777 | 10.00 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-group-cow | 49.056 | 95.888 | 62.12 | 62.11 | 0.001 | 15.78 | 32 | 32 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 15.990 | 17.106 | 158.99 | 158.98 | 0.001 | 15.38 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 9.045 | 18.118 | 236.09 | 218.63 | 10.814 | 15.33 | 0 | 4 | 192.00 |
| 100000 | 8 | stale | reference | 27.080 | 3.994 | 213.64 | 206.99 | 4.686 | 10.02 | 0 | — | 160.97 |

Le generazioni UPDATE escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
dei soli UPDATE comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/UPDATE dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.
