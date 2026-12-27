# Pubblicazione raggruppata di UPDATE e DELETE sulla stessa tabella

Una tabella di tre BIGINT, 32 mutazioni alternate DELETE e UPDATE su intervalli disgiunti di sei chiavi (tre presenti e tre assenti), 3 ripetizioni appaiate.
La tabella riporta le mediane delle osservazioni e dei quantili calcolati per ripetizione.
I retry sono serializzati e misurati dopo il completamento di tutti i primi tentativi.
I writer alternano DELETE e UPDATE. Lo scenario stale inserisce e cancella una riga indipendente
dopo ogni tornata di preparazione, prima del commit. Il riferimento usa il proprio gate di scrittura
seriale; le mutazioni e gli oracoli restano equivalenti. Le misure iniziano su catalogo riaperto e
comprendono la preparazione, le mutazioni strutturali, l'acknowledgement e il checkpoint finale.
I profili native mantengono il default durevole dei piccoli checkpoint. Automatico, individuale ed esplicito selezionano la sola ammissione del gruppo.
RSS di picco del processo fino al checkpoint, inclusa la costruzione del fixture; la verifica completa
della tabella avviene fuori dal tempo misurato e viene ripetuta dopo riapertura.

| Righe | Writer | Scenario | Profilo | Submission→ack P50 (ms) | Commit P95 (ms) | Mutazioni/s prima del checkpoint | Mutazioni/s completi | Checkpoint (ms) | RSS picco (MiB) | Conflitti | Generazioni principali | WAL pre-checkpoint (KiB) |
| ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | steady | prior-ordinary | 3.758 | 14.025 | 201.57 | 188.79 | 9.832 | 10.33 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-automatic | 3.835 | 14.680 | 194.25 | 182.36 | 10.872 | 10.38 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-ordinary | 3.844 | 13.849 | 200.33 | 187.55 | 10.830 | 10.45 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | candidate-explicit | 3.903 | 14.849 | 185.22 | 174.32 | 10.841 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 1 | steady | reference | 3.970 | 4.058 | 257.86 | 251.08 | 3.337 | 7.11 | 0 | — | 132.80 |
| 10000 | 1 | stale | prior-ordinary | 5.004 | 16.847 | 55.69 | 54.65 | 10.921 | 10.64 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-automatic | 4.994 | 15.982 | 55.98 | 55.02 | 10.944 | 10.73 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-ordinary | 5.016 | 15.982 | 56.06 | 54.93 | 9.839 | 10.70 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | candidate-explicit | 4.947 | 15.871 | 56.65 | 55.58 | 10.823 | 10.73 | 0 | 32 | 192.00 |
| 10000 | 1 | stale | reference | 3.949 | 4.044 | 87.61 | 86.44 | 4.862 | 7.06 | 0 | — | 390.30 |
| 10000 | 2 | steady | prior-ordinary | 8.670 | 19.606 | 178.05 | 168.76 | 11.773 | 10.47 | 0 | 32 | 320.00 |
| 10000 | 2 | steady | candidate-automatic | 4.433 | 14.753 | 340.85 | 303.04 | 10.796 | 10.67 | 0 | 16 | 256.00 |
| 10000 | 2 | steady | candidate-ordinary | 8.775 | 19.609 | 182.72 | 170.47 | 10.857 | 10.52 | 0 | 32 | 320.00 |
| 10000 | 2 | steady | candidate-explicit | 3.868 | 14.797 | 352.55 | 318.04 | 9.902 | 10.34 | 0 | 16 | 256.00 |
| 10000 | 2 | steady | reference | 7.154 | 4.016 | 260.12 | 253.21 | 3.228 | 7.16 | 0 | — | 132.80 |
| 10000 | 2 | stale | prior-ordinary | 9.985 | 21.032 | 81.89 | 80.48 | 6.729 | 10.75 | 0 | 32 | 32.00 |
| 10000 | 2 | stale | candidate-automatic | 5.091 | 18.039 | 107.09 | 103.37 | 10.830 | 10.97 | 0 | 16 | 192.00 |
| 10000 | 2 | stale | candidate-ordinary | 9.972 | 20.945 | 83.84 | 82.36 | 6.656 | 10.77 | 0 | 32 | 32.00 |
| 10000 | 2 | stale | candidate-explicit | 6.036 | 18.020 | 104.96 | 101.06 | 11.762 | 11.00 | 0 | 16 | 192.00 |
| 10000 | 2 | stale | reference | 7.912 | 4.010 | 130.68 | 128.47 | 3.565 | 7.22 | 0 | — | 261.55 |
| 10000 | 4 | steady | prior-ordinary | 18.304 | 29.263 | 173.15 | 165.27 | 9.635 | 10.69 | 0 | 32 | 320.00 |
| 10000 | 4 | steady | candidate-automatic | 5.268 | 15.508 | 573.60 | 494.99 | 10.676 | 10.59 | 0 | 8 | 448.00 |
| 10000 | 4 | steady | candidate-ordinary | 17.458 | 27.494 | 184.20 | 174.38 | 9.759 | 10.81 | 0 | 32 | 320.00 |
| 10000 | 4 | steady | candidate-explicit | 5.227 | 15.492 | 583.23 | 487.93 | 9.891 | 10.44 | 0 | 8 | 448.00 |
| 10000 | 4 | steady | reference | 15.971 | 4.899 | 242.63 | 230.53 | 3.131 | 7.42 | 0 | — | 132.80 |
| 10000 | 4 | stale | prior-ordinary | 21.965 | 31.075 | 106.05 | 103.38 | 7.590 | 10.97 | 0 | 32 | 32.00 |
| 10000 | 4 | stale | candidate-automatic | 6.960 | 8.905 | 197.58 | 186.32 | 9.732 | 11.25 | 0 | 8 | 352.00 |
| 10000 | 4 | stale | candidate-ordinary | 22.965 | 31.855 | 103.57 | 100.69 | 9.733 | 11.09 | 0 | 32 | 112.00 |
| 10000 | 4 | stale | candidate-explicit | 6.922 | 8.078 | 204.28 | 191.13 | 10.726 | 11.12 | 0 | 8 | 352.00 |
| 10000 | 4 | stale | reference | 15.984 | 4.076 | 165.25 | 160.99 | 5.106 | 7.44 | 0 | — | 197.18 |
| 10000 | 8 | steady | prior-ordinary | 46.005 | 46.532 | 175.02 | 164.45 | 11.709 | 11.20 | 0 | 32 | 320.00 |
| 10000 | 8 | steady | candidate-automatic | 5.016 | 5.888 | 1285.22 | 899.53 | 10.672 | 10.78 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | candidate-ordinary | 46.013 | 48.934 | 174.16 | 164.49 | 11.364 | 11.36 | 0 | 32 | 320.00 |
| 10000 | 8 | steady | candidate-explicit | 5.021 | 5.801 | 1194.71 | 848.96 | 10.839 | 10.77 | 0 | 4 | 464.00 |
| 10000 | 8 | steady | reference | 30.920 | 4.008 | 250.61 | 241.63 | 3.837 | 7.77 | 0 | — | 132.80 |
| 10000 | 8 | stale | prior-ordinary | 50.133 | 50.909 | 132.87 | 126.20 | 12.591 | 11.56 | 0 | 32 | 320.00 |
| 10000 | 8 | stale | candidate-automatic | 8.919 | 9.062 | 377.81 | 334.97 | 10.827 | 11.00 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | candidate-ordinary | 47.839 | 50.860 | 136.34 | 130.37 | 9.600 | 11.59 | 0 | 32 | 320.00 |
| 10000 | 8 | stale | candidate-explicit | 9.064 | 9.071 | 377.84 | 331.65 | 11.774 | 10.98 | 0 | 4 | 368.00 |
| 10000 | 8 | stale | reference | 32.002 | 4.069 | 196.90 | 192.34 | 3.849 | 7.75 | 0 | — | 164.99 |
| 100000 | 1 | steady | prior-ordinary | 3.871 | 15.868 | 169.13 | 160.63 | 10.862 | 14.22 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-automatic | 3.880 | 15.885 | 181.51 | 170.94 | 10.901 | 14.39 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-ordinary | 3.894 | 14.932 | 184.77 | 174.78 | 10.931 | 14.31 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | candidate-explicit | 4.769 | 15.924 | 164.39 | 154.92 | 11.035 | 14.28 | 0 | 32 | 320.00 |
| 100000 | 1 | steady | reference | 3.972 | 4.053 | 260.24 | 251.47 | 4.220 | 8.91 | 0 | — | 128.78 |
| 100000 | 1 | stale | prior-ordinary | 4.940 | 15.879 | 56.11 | 54.97 | 11.823 | 14.72 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-automatic | 4.994 | 17.009 | 53.15 | 52.20 | 10.839 | 14.91 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-ordinary | 4.999 | 15.991 | 54.60 | 53.59 | 10.960 | 14.89 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | candidate-explicit | 5.020 | 15.990 | 52.36 | 51.36 | 10.960 | 14.91 | 0 | 32 | 224.00 |
| 100000 | 1 | stale | reference | 3.937 | 4.002 | 90.38 | 88.86 | 5.944 | 8.84 | 0 | — | 394.33 |
| 100000 | 2 | steady | prior-ordinary | 8.821 | 19.771 | 158.71 | 149.92 | 10.970 | 14.34 | 0 | 32 | 320.00 |
| 100000 | 2 | steady | candidate-automatic | 4.722 | 15.667 | 313.14 | 268.14 | 10.896 | 14.45 | 0 | 16 | 256.00 |
| 100000 | 2 | steady | candidate-ordinary | 8.815 | 19.612 | 169.09 | 159.91 | 10.847 | 14.53 | 0 | 32 | 320.00 |
| 100000 | 2 | steady | candidate-explicit | 3.904 | 14.762 | 309.87 | 282.01 | 9.857 | 14.42 | 0 | 16 | 256.00 |
| 100000 | 2 | steady | reference | 7.079 | 4.246 | 264.93 | 254.22 | 5.082 | 8.86 | 0 | — | 128.78 |
| 100000 | 2 | stale | prior-ordinary | 9.932 | 20.034 | 78.80 | 77.65 | 7.748 | 14.80 | 0 | 32 | 32.00 |
| 100000 | 2 | stale | candidate-automatic | 5.021 | 17.973 | 102.83 | 99.03 | 11.843 | 15.06 | 0 | 16 | 224.00 |
| 100000 | 2 | stale | candidate-ordinary | 9.990 | 20.948 | 79.65 | 78.31 | 6.756 | 14.95 | 0 | 32 | 32.00 |
| 100000 | 2 | stale | candidate-explicit | 5.996 | 17.923 | 100.56 | 97.25 | 10.840 | 15.14 | 0 | 16 | 224.00 |
| 100000 | 2 | stale | reference | 7.128 | 4.005 | 132.90 | 130.54 | 5.425 | 8.97 | 0 | — | 265.58 |
| 100000 | 4 | steady | prior-ordinary | 18.563 | 30.533 | 151.50 | 144.07 | 11.792 | 14.59 | 0 | 32 | 320.00 |
| 100000 | 4 | steady | candidate-automatic | 4.512 | 15.523 | 530.61 | 449.85 | 10.772 | 14.59 | 0 | 8 | 448.00 |
| 100000 | 4 | steady | candidate-ordinary | 18.544 | 29.505 | 166.55 | 156.97 | 11.776 | 14.73 | 0 | 32 | 320.00 |
| 100000 | 4 | steady | candidate-explicit | 5.419 | 16.539 | 482.54 | 408.91 | 11.833 | 14.67 | 0 | 8 | 448.00 |
| 100000 | 4 | steady | reference | 13.997 | 4.021 | 270.10 | 261.12 | 4.037 | 9.11 | 0 | — | 128.78 |
| 100000 | 4 | stale | prior-ordinary | 18.987 | 28.061 | 106.61 | 104.22 | 6.877 | 14.95 | 0 | 32 | 48.00 |
| 100000 | 4 | stale | candidate-automatic | 6.186 | 7.023 | 191.30 | 179.66 | 10.844 | 14.91 | 0 | 8 | 384.00 |
| 100000 | 4 | stale | candidate-ordinary | 19.026 | 30.041 | 108.20 | 104.68 | 6.776 | 15.27 | 0 | 32 | 48.00 |
| 100000 | 4 | stale | candidate-explicit | 6.965 | 7.055 | 184.68 | 173.82 | 10.799 | 14.86 | 0 | 8 | 384.00 |
| 100000 | 4 | stale | reference | 13.993 | 4.010 | 184.29 | 178.99 | 5.035 | 9.14 | 0 | — | 201.20 |
| 100000 | 8 | steady | prior-ordinary | 45.003 | 46.038 | 159.03 | 151.57 | 10.779 | 15.17 | 0 | 32 | 320.00 |
| 100000 | 8 | steady | candidate-automatic | 6.077 | 17.138 | 698.89 | 603.54 | 6.835 | 14.95 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | candidate-ordinary | 43.974 | 45.955 | 170.78 | 162.26 | 10.071 | 15.28 | 0 | 32 | 320.00 |
| 100000 | 8 | steady | candidate-explicit | 5.989 | 17.025 | 699.64 | 597.61 | 6.880 | 14.89 | 0 | 4 | 208.00 |
| 100000 | 8 | steady | reference | 31.920 | 4.196 | 243.93 | 235.46 | 4.714 | 9.55 | 0 | — | 128.78 |
| 100000 | 8 | stale | prior-ordinary | 48.988 | 49.917 | 123.44 | 118.47 | 10.834 | 15.42 | 0 | 32 | 320.00 |
| 100000 | 8 | stale | candidate-automatic | 8.952 | 18.944 | 307.65 | 276.18 | 11.689 | 15.22 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | candidate-ordinary | 48.914 | 49.014 | 133.10 | 126.91 | 10.831 | 15.69 | 0 | 32 | 320.00 |
| 100000 | 8 | stale | candidate-explicit | 9.033 | 19.080 | 307.06 | 277.40 | 11.740 | 15.34 | 0 | 4 | 288.00 |
| 100000 | 8 | stale | reference | 29.973 | 4.032 | 209.36 | 202.82 | 4.923 | 9.53 | 0 | — | 160.97 |

Le generazioni delle mutazioni principali escludono le due mutazioni strutturali di ogni tornata stale. Il throughput
delle sole mutazioni principali comprende comunque quelle mutazioni; la tabella CSV riporta anche il throughput di
tutte le mutazioni. Le latenze per commit del riferimento e di GlifiStore hanno confini distinti
perché il riferimento esegue il proprio BEGIN/mutazione dentro l'attesa serializzata di submission.
Il rapporto appaiato usa ogni osservazione con la stessa coordinata e ripetizione.
