# Qualificazione delle JOIN relazionali su chiavi composte

Otto profili con cinque osservazioni indipendenti per ciascun braccio delta e consolidato, precedente e candidato, e per il motore SQL di riferimento. Ogni query misurata restituisce sei celle ordinate per ogni coppia corrispondente e soddisfa l'oracolo indipendente completo di coppie e valori. I descrittori nativi vengono verificati dopo la misura per accertare la rappresentazione fisica.

La prima query segue la riapertura del database durevole. La popolazione dei campioni caldi esclude la prima query. Ogni latenza misura la chiamata pubblica di query, inclusi binding, letture delle sorgenti, JOIN, ordinamento richiesto e materializzazione. Le misure di processo nel ciclo comprendono la verifica indipendente dopo ogni chiamata. Il picco RSS include la preparazione e la riapertura, con una misura separata del picco precedente al ciclo.

Il piccolo profilo USING raggiunge la soglia di ammissione inline. Il piccolo profilo ON usa il comparatore ordinario. I profili USING/NATURAL inline e paginati esercitano tuple di interi con segno ripetute e sorgenti promosse. Il profilo ON selettivo si avvicina al limite del lavoro logico delle coppie nell'algoritmo ordinario. Il profilo ON skew presenta tuple destre ripetute. Le verifiche native di fallimento SQL avvengono fuori dagli intervalli misurati e comprendono errori di proiezione e precedenza del limite di lavoro ON. Il motore di riferimento adotta il proprio contratto per il limite di lavoro e la divisione.

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/compound-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/compound-raw.jsonl) · [Ambiente](compound-environment.json) · [Comandi](compound-commands.jsonl)

## Mediana delle query calde

| Profilo | Sinistra × destra | Coppie | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Speedup delta | Speedup consolidato |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| using-small | 16 × 8 | 15 | 17,42 µs | 14,75 µs | 14,67 µs | 16,58 µs | 24,46 µs | 1,039× | 1,035× |
| using-inline | 4.096 × 64 | 7.710 | 2,807 ms | 2,796 ms | 2,897 ms | 2,897 ms | 3,172 ms | 1,005× | 0,993× |
| natural-inline | 4.096 × 64 | 7.710 | 2,777 ms | 2,772 ms | 2,907 ms | 2,886 ms | 3,178 ms | 0,994× | 1,005× |
| using-paged | 20.000 × 20.000 | 37.646 | 337,455 ms | 29,400 ms | 337,702 ms | 30,542 ms | 28,334 ms | 11,459× | 11,067× |
| natural-paged | 20.000 × 20.000 | 18.823 | 95,581 ms | 16,937 ms | 96,458 ms | 18,132 ms | 20,886 ms | 5,628× | 5,301× |
| on-small | 16 × 8 | 15 | 59,46 µs | 55,71 µs | 50,67 µs | 50,83 µs | 24,54 µs | 0,971× | 0,997× |
| on-selective | 1.024 × 1.024 | 963 | 732,62 µs | 730,50 µs | 816,88 µs | 829,29 µs | 955,12 µs | 1,006× | 0,992× |
| on-skew | 512 × 256 | 15.392 | 3,192 ms | 3,195 ms | 3,235 ms | 3,275 ms | 5,217 ms | 1,004× | 0,988× |

Lo speedup è l'inverso della mediana dei cinque rapporti appaiati candidato/precedente delle mediane calde. Valori superiori a uno indicano una riduzione della latenza.

## Picco della memoria residente fino alla fine delle query

| Profilo | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: |
| using-small | 8,062 MiB | 8,172 MiB | 8,578 MiB | 8,641 MiB | 6,812 MiB |
| using-inline | 10,656 MiB | 10,875 MiB | 10,969 MiB | 11,297 MiB | 9,141 MiB |
| natural-inline | 10,578 MiB | 10,844 MiB | 10,984 MiB | 11,281 MiB | 9,141 MiB |
| using-paged | 24,141 MiB | 23,375 MiB | 28,109 MiB | 27,266 MiB | 21,094 MiB |
| natural-paged | 20,328 MiB | 18,516 MiB | 24,375 MiB | 22,797 MiB | 13,766 MiB |
| on-small | 8,047 MiB | 8,000 MiB | 8,578 MiB | 8,578 MiB | 6,828 MiB |
| on-selective | 8,938 MiB | 8,953 MiB | 9,688 MiB | 9,969 MiB | 7,344 MiB |
| on-skew | 11,922 MiB | 12,000 MiB | 12,156 MiB | 12,359 MiB | 11,094 MiB |

## Risultati completi per profilo

Il rapporto candidato/precedente è la mediana dei rapporti delle singole osservazioni appaiate. Un trattino indica un rapporto indisponibile per un denominatore nullo. Il throughput usa la somma degli intervalli delle chiamate pubbliche di query. Un rapporto superiore a uno indica un aumento del throughput.

### using-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 249,71 µs | 271,42 µs | 362,04 µs | 393,29 µs | 78,58 µs | 1,037× | 1,022× |
| Query calda P50 | 17,42 µs | 14,75 µs | 14,67 µs | 16,58 µs | 24,46 µs | 0,963× | 0,966× |
| Query calda P95 | 27,21 µs | 30,75 µs | 28,67 µs | 31,25 µs | 35,75 µs | 1,130× | 1,090× |
| Somma delle durate delle query | 870,42 µs | 820,33 µs | 943,67 µs | 1,007 ms | 906,16 µs | 0,992× | 0,962× |
| Righe restituite/s | 551.458 | 585.128 | 508.653 | 476.683 | 529.705 | 1,008× | 1,039× |
| Preparazione durevole e chiusura | 44,872 ms | 45,351 ms | 57,402 ms | 57,888 ms | 20,103 ms | 1,006× | 1,011× |
| Riapertura | 282,75 µs | 401,79 µs | 285,00 µs | 311,96 µs | 480,38 µs | 1,390× | 0,978× |
| Ciclo di query compreso oracolo | 912,33 µs | 848,54 µs | 971,67 µs | 1,038 ms | 943,83 µs | 0,993× | 0,970× |
| CPU del processo nel ciclo di query | 923,00 µs | 877,00 µs | 999,00 µs | 1,066 ms | 955,00 µs | 0,995× | 0,967× |
| Picco RSS prima delle query | 7,203 MiB | 7,250 MiB | 7,594 MiB | 7,641 MiB | 6,594 MiB | 1,009× | 1,006× |
| Picco RSS fino alla fine delle query | 8,062 MiB | 8,172 MiB | 8,578 MiB | 8,641 MiB | 6,812 MiB | 1,010× | 1,011× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

### using-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,280 ms | 3,263 ms | 3,388 ms | 3,458 ms | 3,581 ms | 1,001× | 1,016× |
| Query calda P50 | 2,807 ms | 2,796 ms | 2,897 ms | 2,897 ms | 3,172 ms | 0,995× | 1,007× |
| Query calda P95 | 2,864 ms | 2,840 ms | 2,954 ms | 2,981 ms | 3,219 ms | 0,994× | 0,998× |
| Somma delle durate delle query | 20,155 ms | 20,073 ms | 20,877 ms | 20,943 ms | 22,682 ms | 0,997× | 1,001× |
| Righe restituite/s | 2.677.803 | 2.688.670 | 2.585.162 | 2.577.020 | 2.379.416 | 1,003× | 0,999× |
| Preparazione durevole e chiusura | 46,139 ms | 46,976 ms | 60,113 ms | 59,439 ms | 23,820 ms | 1,015× | 0,989× |
| Riapertura | 214,29 µs | 210,83 µs | 216,83 µs | 211,88 µs | 459,38 µs | 0,998× | 1,001× |
| Ciclo di query compreso oracolo | 22,548 ms | 22,496 ms | 23,255 ms | 23,357 ms | 25,079 ms | 0,997× | 1,001× |
| CPU del processo nel ciclo di query | 22,267 ms | 22,172 ms | 22,918 ms | 23,055 ms | 25,089 ms | 0,996× | 1,011× |
| Picco RSS prima delle query | 8,469 MiB | 8,453 MiB | 8,719 MiB | 8,734 MiB | 6,984 MiB | 0,998× | 1,004× |
| Picco RSS fino alla fine delle query | 10,656 MiB | 10,875 MiB | 10,969 MiB | 11,297 MiB | 9,141 MiB | 1,021× | 1,030× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,000 MiB | 1,000× | 1,000× |

### natural-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,230 ms | 3,233 ms | 3,439 ms | 3,450 ms | 3,555 ms | 0,996× | 1,003× |
| Query calda P50 | 2,777 ms | 2,772 ms | 2,907 ms | 2,886 ms | 3,178 ms | 1,006× | 0,995× |
| Query calda P95 | 2,848 ms | 2,844 ms | 2,977 ms | 2,939 ms | 3,220 ms | 1,006× | 0,994× |
| Somma delle durate delle query | 20,045 ms | 20,001 ms | 20,912 ms | 20,857 ms | 22,673 ms | 1,005× | 0,997× |
| Righe restituite/s | 2.692.431 | 2.698.320 | 2.580.872 | 2.587.667 | 2.380.355 | 0,995× | 1,003× |
| Preparazione durevole e chiusura | 47,227 ms | 46,594 ms | 58,210 ms | 59,225 ms | 24,013 ms | 0,967× | 1,028× |
| Riapertura | 214,25 µs | 211,42 µs | 214,54 µs | 210,88 µs | 461,33 µs | 0,968× | 0,986× |
| Ciclo di query compreso oracolo | 22,449 ms | 22,358 ms | 23,332 ms | 23,265 ms | 25,112 ms | 1,003× | 0,994× |
| CPU del processo nel ciclo di query | 22,134 ms | 22,049 ms | 23,026 ms | 22,974 ms | 25,122 ms | 1,003× | 0,994× |
| Picco RSS prima delle query | 8,469 MiB | 8,453 MiB | 8,688 MiB | 8,688 MiB | 7,016 MiB | 0,996× | 0,998× |
| Picco RSS fino alla fine delle query | 10,578 MiB | 10,844 MiB | 10,984 MiB | 11,281 MiB | 9,141 MiB | 1,021× | 1,028× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,902 MiB | 0,000 MiB | 1,000× | 1,000× |

### using-paged · 20.000 × 20.000 righe sorgente · 37.646 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 336,715 ms | 31,123 ms | 338,312 ms | 31,892 ms | 30,424 ms | 0,092× | 0,094× |
| Query calda P50 | 337,455 ms | 29,400 ms | 337,702 ms | 30,542 ms | 28,334 ms | 0,087× | 0,090× |
| Query calda P95 | 338,513 ms | 30,055 ms | 346,935 ms | 31,408 ms | 28,430 ms | 0,088× | 0,090× |
| Somma delle durate delle query | 1.685,653 ms | 149,785 ms | 1.700,259 ms | 154,804 ms | 143,462 ms | 0,088× | 0,092× |
| Righe restituite/s | 111.666 | 1.256.666 | 110.707 | 1.215.928 | 1.312.051 | 11,327× | 10,895× |
| Preparazione durevole e chiusura | 72,160 ms | 74,324 ms | 99,629 ms | 99,028 ms | 43,914 ms | 1,031× | 0,977× |
| Riapertura | 217,04 µs | 234,25 µs | 263,46 µs | 258,75 µs | 457,04 µs | 1,042× | 0,991× |
| Ciclo di query compreso oracolo | 1.694,200 ms | 158,253 ms | 1.708,706 ms | 163,276 ms | 152,195 ms | 0,093× | 0,096× |
| CPU del processo nel ciclo di query | 1.685,548 ms | 156,279 ms | 1.699,235 ms | 161,253 ms | 152,208 ms | 0,092× | 0,096× |
| Picco RSS prima delle query | 12,734 MiB | 12,734 MiB | 18,297 MiB | 18,312 MiB | 7,734 MiB | 0,996× | 1,001× |
| Picco RSS fino alla fine delle query | 24,141 MiB | 23,375 MiB | 28,109 MiB | 27,266 MiB | 21,094 MiB | 0,968× | 0,970× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 24,473 MiB | 7,578 MiB | 24,473 MiB | 7,578 MiB | 0,000 MiB | 0,310× | 0,310× |

### natural-paged · 20.000 × 20.000 righe sorgente · 18.823 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 96,628 ms | 17,953 ms | 97,758 ms | 18,967 ms | 22,547 ms | 0,186× | 0,194× |
| Query calda P50 | 95,581 ms | 16,937 ms | 96,458 ms | 18,132 ms | 20,886 ms | 0,178× | 0,189× |
| Query calda P95 | 95,923 ms | 17,373 ms | 97,260 ms | 18,358 ms | 21,233 ms | 0,181× | 0,188× |
| Somma delle durate delle query | 479,302 ms | 86,129 ms | 484,994 ms | 91,845 ms | 106,393 ms | 0,180× | 0,189× |
| Righe restituite/s | 196.358 | 1.092.720 | 194.054 | 1.024.716 | 884.595 | 5,547× | 5,281× |
| Preparazione durevole e chiusura | 70,321 ms | 72,778 ms | 98,992 ms | 99,422 ms | 44,163 ms | 1,033× | 1,004× |
| Riapertura | 229,83 µs | 225,33 µs | 255,58 µs | 268,46 µs | 445,29 µs | 0,996× | 1,002× |
| Ciclo di query compreso oracolo | 483,786 ms | 90,267 ms | 489,173 ms | 95,963 ms | 110,994 ms | 0,187× | 0,196× |
| CPU del processo nel ciclo di query | 477,722 ms | 88,451 ms | 483,601 ms | 94,166 ms | 111,005 ms | 0,186× | 0,195× |
| Picco RSS prima delle query | 12,750 MiB | 12,703 MiB | 18,312 MiB | 18,312 MiB | 7,750 MiB | 0,996× | 1,000× |
| Picco RSS fino alla fine delle query | 20,328 MiB | 18,516 MiB | 24,375 MiB | 22,797 MiB | 13,766 MiB | 0,910× | 0,935× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 15,117 MiB | 6,855 MiB | 15,117 MiB | 6,855 MiB | 0,000 MiB | 0,453× | 0,453× |

### on-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 298,38 µs | 263,83 µs | 441,12 µs | 416,08 µs | 80,50 µs | 0,919× | 0,943× |
| Query calda P50 | 59,46 µs | 55,71 µs | 50,67 µs | 50,83 µs | 24,54 µs | 1,030× | 1,003× |
| Query calda P95 | 73,33 µs | 64,29 µs | 72,83 µs | 63,50 µs | 35,42 µs | 1,047× | 0,877× |
| Somma delle durate delle query | 2,233 ms | 2,015 ms | 2,135 ms | 2,116 ms | 906,88 µs | 1,021× | 0,960× |
| Righe restituite/s | 214.917 | 238.258 | 224.789 | 226.790 | 529.290 | 0,980× | 1,042× |
| Preparazione durevole e chiusura | 45,014 ms | 44,390 ms | 57,772 ms | 57,458 ms | 21,072 ms | 0,989× | 1,001× |
| Riapertura | 284,08 µs | 243,46 µs | 287,38 µs | 285,67 µs | 507,58 µs | 0,965× | 1,012× |
| Ciclo di query compreso oracolo | 2,272 ms | 2,049 ms | 2,169 ms | 2,149 ms | 945,71 µs | 1,021× | 0,962× |
| CPU del processo nel ciclo di query | 2,282 ms | 2,065 ms | 2,199 ms | 2,173 ms | 954,00 µs | 1,019× | 0,953× |
| Picco RSS prima delle query | 7,203 MiB | 7,203 MiB | 7,609 MiB | 7,625 MiB | 6,609 MiB | 1,000× | 0,996× |
| Picco RSS fino alla fine delle query | 8,047 MiB | 8,000 MiB | 8,578 MiB | 8,578 MiB | 6,828 MiB | 0,990× | 0,995× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

### on-selective · 1.024 × 1.024 righe sorgente · 963 coppie risultanti

3 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 984,83 µs | 1,011 ms | 1,115 ms | 1,146 ms | 1,098 ms | 1,006× | 1,043× |
| Query calda P50 | 732,62 µs | 730,50 µs | 816,88 µs | 829,29 µs | 955,12 µs | 0,994× | 1,008× |
| Query calda P95 | 746,42 µs | 762,79 µs | 850,96 µs | 870,50 µs | 963,75 µs | 1,012× | 1,024× |
| Somma delle durate delle query | 2,474 ms | 2,483 ms | 2,785 ms | 2,846 ms | 3,023 ms | 1,016× | 1,019× |
| Righe restituite/s | 1.167.764 | 1.163.317 | 1.037.265 | 1.015.079 | 955.607 | 0,984× | 0,981× |
| Preparazione durevole e chiusura | 47,268 ms | 45,050 ms | 57,695 ms | 58,434 ms | 21,997 ms | 0,978× | 1,025× |
| Riapertura | 243,96 µs | 240,42 µs | 250,21 µs | 275,83 µs | 472,96 µs | 0,931× | 0,964× |
| Ciclo di query compreso oracolo | 2,625 ms | 2,634 ms | 2,937 ms | 3,005 ms | 3,158 ms | 1,015× | 1,021× |
| CPU del processo nel ciclo di query | 2,634 ms | 2,643 ms | 2,948 ms | 3,014 ms | 3,167 ms | 1,014× | 1,020× |
| Picco RSS prima delle query | 7,859 MiB | 7,859 MiB | 8,641 MiB | 8,672 MiB | 6,891 MiB | 0,998× | 1,002× |
| Picco RSS fino alla fine delle query | 8,938 MiB | 8,953 MiB | 9,688 MiB | 9,969 MiB | 7,344 MiB | 0,998× | 1,029× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

### on-skew · 512 × 256 righe sorgente · 15.392 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 3,979 ms | 3,844 ms | 3,840 ms | 3,917 ms | 5,734 ms | 0,991× | 1,003× |
| Query calda P50 | 3,192 ms | 3,195 ms | 3,235 ms | 3,275 ms | 5,217 ms | 0,996× | 1,012× |
| Query calda P95 | 3,236 ms | 3,267 ms | 3,386 ms | 3,423 ms | 5,298 ms | 0,999× | 1,049× |
| Somma delle durate delle query | 16,764 ms | 16,778 ms | 17,097 ms | 17,268 ms | 26,765 ms | 0,992× | 1,010× |
| Righe restituite/s | 4.590.870 | 4.586.868 | 4.501.440 | 4.456.702 | 2.875.442 | 1,008× | 0,990× |
| Preparazione durevole e chiusura | 44,413 ms | 42,400 ms | 57,965 ms | 57,462 ms | 22,017 ms | 0,979× | 1,001× |
| Riapertura | 232,71 µs | 217,62 µs | 215,62 µs | 209,12 µs | 466,00 µs | 1,002× | 0,980× |
| Ciclo di query compreso oracolo | 20,035 ms | 20,066 ms | 20,338 ms | 20,782 ms | 30,220 ms | 0,991× | 1,024× |
| CPU del processo nel ciclo di query | 19,797 ms | 19,866 ms | 20,160 ms | 20,529 ms | 30,229 ms | 0,993× | 1,018× |
| Picco RSS prima delle query | 7,828 MiB | 7,875 MiB | 8,438 MiB | 8,422 MiB | 6,828 MiB | 1,008× | 0,998× |
| Picco RSS fino alla fine delle query | 11,922 MiB | 12,000 MiB | 12,156 MiB | 12,359 MiB | 11,094 MiB | 1,005× | 1,012× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,000 MiB | 1,000× | 1,000× |

