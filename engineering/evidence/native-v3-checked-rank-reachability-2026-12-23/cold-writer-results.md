# Prima preparazione a catalogo freddo e scritture raggruppate

Confronto appaiato sulle stesse modalità fisiche, con 5 ripetizioni, 64 aggiornamenti e oracoli
completi sulle celle e sulla riapertura. La prima tornata comprende esattamente il numero di
writer ammessi; la mediana delle tornate successive esclude quella preparazione iniziale.
Il throughput completo comprende la preparazione, la pubblicazione e il checkpoint.

| Righe | Writer | Modalità | Preparazione fredda max mediana (ms) | Preparazione calda P50 (µs) | Op/s | RSS picco (MiB) | Generazioni |
| ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 10000 | 1 | prior-ordinary | 82.362 | 171.958 | 73.78 | 10.000 | 64 |
| 10000 | 1 | candidate-ordinary | 2.316 | 184.250 | 75.44 | 10.031 | 64 |
| 10000 | 1 | prior-group-cow | 80.885 | 170.750 | 71.69 | 10.016 | 64 |
| 10000 | 1 | candidate-group-cow | 2.394 | 180.959 | 75.97 | 10.016 | 64 |
| 10000 | 1 | reference | 0.021 | 23.250 | 264.77 | 7.047 | — |
| 10000 | 8 | prior-ordinary | 81.372 | 387.750 | 69.15 | 11.172 | 64 |
| 10000 | 8 | candidate-ordinary | 2.469 | 439.167 | 73.44 | 11.219 | 64 |
| 10000 | 8 | prior-group-cow | 81.181 | 183.709 | 336.04 | 10.547 | 8 |
| 10000 | 8 | candidate-group-cow | 2.462 | 191.417 | 559.92 | 10.734 | 8 |
| 10000 | 8 | reference | 31.818 | 14013.709 | 235.40 | 7.719 | — |
| 100000 | 1 | prior-ordinary | 818.061 | 175.083 | 40.99 | 14.062 | 64 |
| 100000 | 1 | candidate-ordinary | 20.324 | 177.000 | 84.58 | 14.109 | 64 |
| 100000 | 1 | prior-group-cow | 817.340 | 108.250 | 42.77 | 14.047 | 64 |
| 100000 | 1 | candidate-group-cow | 20.280 | 178.750 | 80.88 | 14.094 | 64 |
| 100000 | 1 | reference | 0.021 | 12.625 | 261.59 | 8.812 | — |
| 100000 | 8 | prior-ordinary | 818.851 | 370.959 | 41.28 | 15.219 | 64 |
| 100000 | 8 | candidate-ordinary | 21.064 | 385.791 | 86.29 | 15.312 | 64 |
| 100000 | 8 | prior-group-cow | 818.365 | 190.625 | 69.91 | 14.688 | 8 |
| 100000 | 8 | candidate-group-cow | 20.378 | 181.667 | 544.31 | 14.781 | 8 |
| 100000 | 8 | reference | 29.729 | 11981.375 | 249.77 | 9.469 | — |

Le modalità ordinary e group-cow conservano lo stesso significato in entrambe le versioni.
La latenza di preparazione del riferimento comprende il suo gate di scrittura; la metrica di
throughput completo conserva i confini equivalenti. Lo stato di cache iniziale descrive un
catalogo appena aperto, senza pretendere di svuotare le cache del sistema operativo.
Le osservazioni grezze mantengono tutte le distribuzioni, gli esiti e la telemetria di processo.
