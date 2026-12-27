# Pubblicazione raggruppata di UPDATE e DELETE sulla stessa tabella

Una tabella di tre BIGINT, 32 mutazioni alternate DELETE e UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano DELETE e UPDATE. Lo scenario stale inserisce e cancella una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
Il profilo group-deferred abilita anche COW per il fallback fuori dalla finestra del redo differito.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
della tabella avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Mutazioni/s prima del checkpoint | Mutazioni/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni principali | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-group-cow | 11.606 | 15.060 | 81.75 | 81.74 | 0.002 | 10.45 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-cow | 11.842 | 13.585 | 79.37 | 79.35 | 0.001 | 10.48 | 0 | 32 | 0.00 |
| 10000 | 1 | steady | candidate-group-deferred | 4.752 | 15.937 | 167.23 | 158.20 | 11.796 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | reference | 3.993 | 4.022 | 247.89 | 239.91 | 4.307 | 7.03 | 0 | — | 132.80 |
| 10000 | 1 | stale | prior-group-cow | 12.000 | 13.902 | 28.13 | 28.13 | 0.002 | 10.69 | 16 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-cow | 12.072 | 13.968 | 27.86 | 27.86 | 0.002 | 10.75 | 0 | 32 | 0.00 |
| 10000 | 1 | stale | candidate-group-deferred | 6.003 | 16.826 | 49.04 | 48.31 | 9.823 | 10.72 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.935 | 4.016 | 85.99 | 84.99 | 4.328 | 7.03 | 0 | — | 390.30 |
| 10000 | 8 | steady | prior-group-cow | 30.203 | 47.715 | 122.48 | 122.45 | 0.002 | 11.33 | 12 | 20 | 0.00 |
| 10000 | 8 | steady | candidate-group-cow | 12.837 | 16.165 | 521.25 | 521.18 | 0.001 | 10.77 | 0 | 4 | 0.00 |
| 10000 | 8 | steady | candidate-group-deferred | 6.002 | 7.757 | 992.12 | 743.29 | 10.747 | 10.84 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | reference | 29.923 | 4.000 | 257.28 | 249.53 | 3.864 | 7.78 | 0 | — | 132.80 |
| 10000 | 8 | stale | prior-group-cow | 16.185 | 48.058 | 89.05 | 89.03 | 0.002 | 11.48 | 16 | 20 | 0.00 |
| 10000 | 8 | stale | candidate-group-cow | 16.013 | 17.030 | 194.24 | 194.23 | 0.001 | 11.34 | 0 | 4 | 0.00 |
| 10000 | 8 | stale | candidate-group-deferred | 8.807 | 9.044 | 353.10 | 312.71 | 10.715 | 11.02 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | reference | 31.927 | 4.122 | 195.45 | 190.96 | 4.413 | 7.81 | 0 | — | 164.99 |
| 100000 | 1 | steady | prior-group-cow | 11.799 | 13.514 | 78.53 | 78.52 | 0.002 | 14.50 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-cow | 11.912 | 15.495 | 75.00 | 74.98 | 0.002 | 14.61 | 0 | 32 | 0.00 |
| 100000 | 1 | steady | candidate-group-deferred | 4.768 | 15.845 | 155.40 | 147.54 | 11.852 | 14.39 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | reference | 3.875 | 4.176 | 267.75 | 258.64 | 4.192 | 8.78 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-group-cow | 11.902 | 13.087 | 28.44 | 28.44 | 0.002 | 14.83 | 16 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-cow | 11.195 | 12.907 | 28.60 | 28.60 | 0.001 | 14.86 | 0 | 32 | 0.00 |
| 100000 | 1 | stale | candidate-group-deferred | 4.973 | 15.977 | 55.39 | 54.47 | 10.925 | 14.89 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | reference | 3.973 | 4.030 | 85.82 | 84.35 | 6.507 | 8.81 | 0 | — | 394.33 |
| 100000 | 8 | steady | prior-group-cow | 28.866 | 44.871 | 127.23 | 127.22 | 0.001 | 15.27 | 12 | 20 | 0.00 |
| 100000 | 8 | steady | candidate-group-cow | 12.094 | 14.494 | 419.89 | 419.83 | 0.001 | 15.03 | 0 | 4 | 0.00 |
| 100000 | 8 | steady | candidate-group-deferred | 5.992 | 16.091 | 505.93 | 451.02 | 7.692 | 14.92 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | reference | 31.939 | 4.023 | 242.16 | 235.36 | 3.818 | 9.52 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-group-cow | 15.938 | 45.011 | 88.50 | 88.49 | 0.001 | 15.73 | 16 | 20 | 0.00 |
| 100000 | 8 | stale | candidate-group-cow | 15.098 | 16.059 | 180.47 | 180.44 | 0.000 | 15.28 | 0 | 4 | 0.00 |
| 100000 | 8 | stale | candidate-group-deferred | 8.126 | 18.975 | 270.45 | 246.09 | 11.730 | 15.23 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | reference | 31.980 | 4.022 | 197.31 | 192.64 | 3.900 | 9.50 | 0 | — | 160.97 |

Le generazioni delle mutazioni principali escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
delle sole mutazioni principali comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/mutazione dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.
