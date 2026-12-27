# JOIN a tre relazioni con intermedi BIGINT nativi

Revisione precedente `4cf2405963b5f9bee1638f368d498d20704279dd`.
Manifesto candidato misurato `e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8`.

Le misure utilizzano copie esatte del database preparato e chiuso da un processo separato.
La query restituisce gli identificativi della relazione principale e due fattori delle
dimensioni, con ordinamento per identificativo. Il probe verifica ciascuna cella e
ciascuna etichetta attraverso una formula indipendente. Il profilo `nullable` contiene
un'espressione CASE di controllo che conserva la descrizione nullable del risultato
derivato. Gli altri profili proiettano direttamente colonne BIGINT nonnullable.

Ogni osservazione misura l'apertura, la prima query, due riscaldamenti verificati
e una serie di chiamate ripetute con gli stessi parametri. Il tempo di esecuzione
termina quando il risultato owning è disponibile. La verifica del risultato avviene
dopo il cronometro. Il picco RSS è quello dell'intero processo di query, che include
l'apertura e la validazione della risposta. Le scritture attribuite comprendono l'intera
sequenza di query e verifiche dopo l'apertura. I file di setup sono esclusi da questo
processo. Ogni profilo contiene cinque serie appaiate con ordine di esecuzione ruotato.

La mediana dei tempi warm di ciascuna serie precede la mediana delle cinque serie.
Minimo e massimo descrivono la dispersione delle mediane per serie. La velocità relativa
è la mediana dei rapporti appaiati precedente/candidato per la stessa rappresentazione.
Il riferimento usa il proprio adapter con preparazione nativa per ciascuna chiamata.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-raw.jsonl) · [Tabella numerica](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-summary.csv) ·
[Comandi](packed-join-commands.jsonl) · [Ambiente e digest](packed-join-environment.json)

| Righe sorgente | Profilo | Revisione | Layout | Apertura µs | Prima query µs | Warm µs, mediana | Min–max µs | Picco RSS MiB | Crescita picco MiB | Scritture MiB | Accelerazione appaiata |
| ---: | --- | --- | --- | ---: | ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 128 | narrow | prior | delta | 251.667 | 340.458 | 23.208 | 22.500–24.958 | 7.344 | 1.406 | 0.000 | — |
| 128 | narrow | candidate | delta | 252.584 | 321.583 | 15.833 | 15.458–20.542 | 7.406 | 1.406 | 0.000 | 1.424× |
| 128 | narrow | prior | consolidated | 244.250 | 433.167 | 22.500 | 22.333–23.250 | 7.578 | 1.641 | 0.000 | — |
| 128 | narrow | candidate | consolidated | 248.875 | 425.625 | 15.750 | 15.416–16.333 | 7.641 | 1.641 | 0.000 | 1.429× |
| 128 | narrow | reference | reference | 765.875 | 65.916 | 17.375 | 17.000–18.167 | 6.547 | 0.125 | 0.000 | — |
| 128 | nullable | prior | delta | 234.125 | 337.833 | 37.708 | 37.625–40.375 | 7.406 | 1.484 | 0.000 | — |
| 128 | nullable | candidate | delta | 243.959 | 357.750 | 33.625 | 33.250–34.958 | 7.594 | 1.578 | 0.000 | 1.123× |
| 128 | nullable | prior | consolidated | 233.500 | 452.708 | 38.084 | 37.375–40.000 | 7.703 | 1.781 | 0.000 | — |
| 128 | nullable | candidate | consolidated | 241.542 | 428.834 | 33.250 | 32.000–34.542 | 7.859 | 1.859 | 0.000 | 1.175× |
| 128 | nullable | reference | reference | 764.458 | 67.167 | 18.958 | 18.875–19.083 | 6.547 | 0.125 | 0.000 | — |
| 10000 | narrow | prior | delta | 258.000 | 1012.875 | 22.375 | 22.208–22.791 | 7.344 | 1.422 | 0.000 | — |
| 10000 | narrow | candidate | delta | 263.042 | 981.708 | 15.625 | 15.250–16.084 | 7.422 | 1.422 | 0.000 | 1.421× |
| 10000 | narrow | prior | consolidated | 257.000 | 1376.834 | 22.375 | 22.333–22.542 | 7.578 | 1.656 | 0.000 | — |
| 10000 | narrow | candidate | consolidated | 260.291 | 1341.625 | 15.500 | 15.333–15.791 | 7.641 | 1.641 | 0.000 | 1.451× |
| 10000 | narrow | reference | reference | 793.500 | 68.708 | 17.500 | 17.333–17.667 | 6.562 | 0.125 | 0.000 | — |
| 10000 | medium | prior | delta | 254.708 | 1327.750 | 886.625 | 873.500–893.292 | 7.703 | 1.781 | 0.000 | — |
| 10000 | medium | candidate | delta | 265.167 | 1202.291 | 808.084 | 801.500–813.375 | 7.719 | 1.703 | 0.000 | 1.091× |
| 10000 | medium | prior | consolidated | 264.417 | 1673.584 | 1126.791 | 1106.750–1146.209 | 7.875 | 1.953 | 0.000 | — |
| 10000 | medium | candidate | consolidated | 279.125 | 1558.750 | 1035.250 | 1022.750–1036.208 | 7.984 | 1.984 | 0.000 | 1.087× |
| 10000 | medium | reference | reference | 792.917 | 172.583 | 103.334 | 99.542–106.208 | 6.672 | 0.234 | 0.000 | — |
| 10000 | wide | prior | delta | 243.750 | 7882.459 | 7495.708 | 7243.625–7559.208 | 8.781 | 2.844 | 6.562 | — |
| 10000 | wide | candidate | delta | 268.042 | 5191.541 | 4508.875 | 4384.916–4614.375 | 8.812 | 2.797 | 4.297 | 1.650× |
| 10000 | wide | prior | consolidated | 235.917 | 8163.292 | 7549.167 | 7484.291–7699.708 | 8.922 | 3.000 | 6.562 | — |
| 10000 | wide | candidate | consolidated | 239.792 | 5451.542 | 4691.583 | 4657.709–4810.500 | 8.984 | 2.969 | 4.297 | 1.604× |
| 10000 | wide | reference | reference | 804.875 | 884.833 | 726.166 | 721.916–731.667 | 7.172 | 0.766 | 0.000 | — |
| 100000 | narrow | prior | delta | 264.667 | 6858.667 | 22.709 | 22.084–23.833 | 7.344 | 1.422 | 0.000 | — |
| 100000 | narrow | candidate | delta | 276.708 | 6788.584 | 15.625 | 15.417–16.209 | 7.422 | 1.406 | 0.000 | 1.445× |
| 100000 | narrow | prior | consolidated | 275.625 | 9789.667 | 22.417 | 21.917–22.709 | 7.578 | 1.641 | 0.000 | — |
| 100000 | narrow | candidate | consolidated | 282.375 | 9655.500 | 15.666 | 15.542–16.250 | 7.688 | 1.672 | 0.000 | 1.412× |
| 100000 | narrow | reference | reference | 806.042 | 66.334 | 17.625 | 17.250–17.917 | 6.547 | 0.125 | 0.000 | — |
| 100000 | wide | prior | delta | 272.708 | 14389.834 | 12826.250 | 12749.708–13305.833 | 8.719 | 2.797 | 5.250 | — |
| 100000 | wide | candidate | delta | 283.958 | 11649.208 | 10336.625 | 10053.417–10404.125 | 8.641 | 2.656 | 3.438 | 1.276× |
| 100000 | wide | prior | consolidated | 267.416 | 17330.041 | 15867.625 | 15448.000–16285.042 | 8.906 | 2.969 | 5.250 | — |
| 100000 | wide | candidate | consolidated | 286.333 | 14224.375 | 12599.584 | 12372.250–12908.625 | 8.859 | 2.859 | 3.438 | 1.243× |
| 100000 | wide | reference | reference | 812.500 | 895.833 | 726.334 | 709.875–742.709 | 7.172 | 0.750 | 0.000 | — |

Le osservazioni delimitano il beneficio del nuovo proprietario fisico e
dell'esecuzione tipizzata nelle forme ammesse. Il confronto integrato comprende
anche gli altri cambiamenti della stessa revisione. Il profilo a parametri ripetuti
mantiene distinti il riutilizzo del range verificato, la prima lettura e l'esecuzione
su intervalli più ampi. La pianificazione generale e il riordino delle JOIN rimangono
obblighi separati.
