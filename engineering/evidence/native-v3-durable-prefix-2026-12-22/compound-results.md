# Qualificazione delle JOIN relazionali su chiavi composte

Otto profili con cinque osservazioni indipendenti per ciascun braccio delta e consolidato, precedente e candidato, e per il motore SQL di riferimento. Ogni query misurata restituisce sei celle ordinate per ogni coppia corrispondente e soddisfa l'oracolo indipendente completo di coppie e valori. I descrittori nativi vengono verificati dopo la misura per accertare la rappresentazione fisica.

La prima query segue la riapertura del database durevole. La popolazione dei campioni caldi esclude la prima query. Ogni latenza misura la chiamata pubblica di query, inclusi binding, letture delle sorgenti, JOIN, ordinamento richiesto e materializzazione. Le misure di processo nel ciclo comprendono la verifica indipendente dopo ogni chiamata. Il picco RSS include la preparazione e la riapertura, con una misura separata del picco precedente al ciclo.

Il piccolo profilo USING raggiunge la soglia di ammissione inline. Il piccolo profilo ON usa il comparatore ordinario. I profili USING/NATURAL inline e paginati esercitano tuple di interi con segno ripetute e sorgenti promosse. Il profilo ON selettivo si avvicina al limite del lavoro logico delle coppie nell'algoritmo ordinario. Il profilo ON skew presenta tuple destre ripetute. Le verifiche native di fallimento SQL avvengono fuori dagli intervalli misurati e comprendono errori di proiezione e precedenza del limite di lavoro ON. Il motore di riferimento adotta il proprio contratto per il limite di lavoro e la divisione.

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/compound-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/compound-raw.jsonl) · [Ambiente](compound-environment.json) · [Comandi](compound-commands.jsonl)

## Mediana delle query calde

| Profilo | Sinistra × destra | Coppie | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Speedup delta | Speedup consolidato |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| using-small | 16 × 8 | 15 | 18,83 µs | 16,92 µs | 17,04 µs | 16,42 µs | 25,08 µs | 1,148× | 1,018× |
| using-inline | 4.096 × 64 | 7.710 | 4,093 ms | 2,794 ms | 4,135 ms | 2,900 ms | 3,178 ms | 1,457× | 1,425× |
| natural-inline | 4.096 × 64 | 7.710 | 4,085 ms | 2,809 ms | 4,140 ms | 2,892 ms | 3,135 ms | 1,450× | 1,434× |
| using-paged | 20.000 × 20.000 | 37.646 | 1.622,970 ms | 334,508 ms | 1.627,863 ms | 336,228 ms | 28,610 ms | 4,848× | 4,821× |
| natural-paged | 20.000 × 20.000 | 18.823 | 294,632 ms | 94,924 ms | 295,343 ms | 96,653 ms | 20,739 ms | 3,105× | 3,067× |
| on-small | 16 × 8 | 15 | 52,96 µs | 50,67 µs | 45,96 µs | 50,42 µs | 25,00 µs | 0,985× | 0,972× |
| on-selective | 1.024 × 1.024 | 963 | 316,732 ms | 628,58 µs | 315,106 ms | 708,58 µs | 960,08 µs | 505,429× | 444,705× |
| on-skew | 512 × 256 | 15.392 | 35,167 ms | 3,227 ms | 35,364 ms | 3,234 ms | 5,238 ms | 11,029× | 11,012× |

Lo speedup è l'inverso della mediana dei cinque rapporti appaiati candidato/precedente delle mediane calde. Valori superiori a uno indicano una riduzione della latenza.

## Picco della memoria residente fino alla fine delle query

| Profilo | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: |
| using-small | 7,859 MiB | 8,062 MiB | 8,578 MiB | 8,719 MiB | 6,797 MiB |
| using-inline | 10,328 MiB | 10,906 MiB | 10,719 MiB | 11,250 MiB | 9,141 MiB |
| natural-inline | 10,391 MiB | 10,906 MiB | 10,641 MiB | 11,266 MiB | 9,125 MiB |
| using-paged | 26,828 MiB | 24,406 MiB | 30,922 MiB | 28,453 MiB | 21,156 MiB |
| natural-paged | 22,953 MiB | 20,547 MiB | 27,094 MiB | 24,688 MiB | 13,766 MiB |
| on-small | 7,828 MiB | 8,062 MiB | 8,328 MiB | 8,797 MiB | 6,781 MiB |
| on-selective | 8,500 MiB | 8,984 MiB | 9,375 MiB | 9,875 MiB | 7,344 MiB |
| on-skew | 11,453 MiB | 12,016 MiB | 11,812 MiB | 12,375 MiB | 11,047 MiB |

## Risultati completi per profilo

Il rapporto candidato/precedente è la mediana dei rapporti delle singole osservazioni appaiate. Un trattino indica un rapporto indisponibile per un denominatore nullo. Il throughput usa la somma degli intervalli delle chiamate pubbliche di query. Un rapporto superiore a uno indica un aumento del throughput.

### using-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 244,08 µs | 270,12 µs | 399,38 µs | 401,54 µs | 90,04 µs | 1,107× | 1,080× |
| Query calda P50 | 18,83 µs | 16,92 µs | 17,04 µs | 16,42 µs | 25,08 µs | 0,871× | 0,983× |
| Query calda P95 | 29,58 µs | 32,17 µs | 32,46 µs | 35,79 µs | 37,50 µs | 1,087× | 1,100× |
| Somma delle durate delle query | 910,13 µs | 897,38 µs | 1,049 ms | 1,028 ms | 930,00 µs | 0,940× | 1,032× |
| Righe restituite/s | 527.399 | 534.892 | 457.378 | 466.719 | 516.130 | 1,063× | 0,969× |
| Preparazione durevole e chiusura | 44,282 ms | 45,063 ms | 59,626 ms | 59,017 ms | 20,984 ms | 1,018× | 0,990× |
| Riapertura | 276,38 µs | 302,92 µs | 387,21 µs | 480,29 µs | 572,29 µs | 1,082× | 1,060× |
| Ciclo di query compreso oracolo | 947,79 µs | 936,33 µs | 1,078 ms | 1,060 ms | 959,38 µs | 0,944× | 1,034× |
| CPU del processo nel ciclo di query | 958,00 µs | 949,00 µs | 1,116 ms | 1,093 ms | 992,00 µs | 0,952× | 1,032× |
| Picco RSS prima delle query | 7,109 MiB | 7,188 MiB | 7,719 MiB | 7,766 MiB | 6,609 MiB | 1,018× | 1,006× |
| Picco RSS fino alla fine delle query | 7,859 MiB | 8,062 MiB | 8,578 MiB | 8,719 MiB | 6,797 MiB | 1,032× | 1,016× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

### using-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 4,458 ms | 3,314 ms | 4,647 ms | 3,520 ms | 3,633 ms | 0,754× | 0,755× |
| Query calda P50 | 4,093 ms | 2,794 ms | 4,135 ms | 2,900 ms | 3,178 ms | 0,686× | 0,702× |
| Query calda P95 | 4,150 ms | 2,899 ms | 4,167 ms | 2,985 ms | 3,241 ms | 0,696× | 0,714× |
| Somma delle durate delle query | 28,964 ms | 20,146 ms | 29,510 ms | 21,008 ms | 22,518 ms | 0,697× | 0,712× |
| Righe restituite/s | 1.863.340 | 2.679.010 | 1.828.887 | 2.568.986 | 2.396.705 | 1,434× | 1,405× |
| Preparazione durevole e chiusura | 47,763 ms | 47,534 ms | 62,827 ms | 62,446 ms | 23,343 ms | 0,995× | 1,023× |
| Riapertura | 209,79 µs | 213,96 µs | 204,83 µs | 211,04 µs | 429,50 µs | 1,005× | 1,028× |
| Ciclo di query compreso oracolo | 31,371 ms | 22,559 ms | 31,889 ms | 23,389 ms | 24,929 ms | 0,720× | 0,734× |
| CPU del processo nel ciclo di query | 31,065 ms | 22,268 ms | 31,571 ms | 23,082 ms | 24,938 ms | 0,718× | 0,732× |
| Picco RSS prima delle query | 8,312 MiB | 8,438 MiB | 8,578 MiB | 8,688 MiB | 7,000 MiB | 1,015× | 1,013× |
| Picco RSS fino alla fine delle query | 10,328 MiB | 10,906 MiB | 10,719 MiB | 11,250 MiB | 9,141 MiB | 1,056× | 1,048× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 1,312 MiB | 0,902 MiB | 1,312 MiB | 0,902 MiB | 0,000 MiB | 0,688× | 0,688× |

### natural-inline · 4.096 × 64 righe sorgente · 7.710 coppie risultanti

7 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 4,537 ms | 3,272 ms | 4,593 ms | 3,469 ms | 3,517 ms | 0,722× | 0,749× |
| Query calda P50 | 4,085 ms | 2,809 ms | 4,140 ms | 2,892 ms | 3,135 ms | 0,690× | 0,697× |
| Query calda P95 | 4,121 ms | 2,871 ms | 4,186 ms | 2,959 ms | 3,154 ms | 0,700× | 0,707× |
| Somma delle durate delle query | 29,068 ms | 20,164 ms | 29,459 ms | 20,940 ms | 22,315 ms | 0,694× | 0,711× |
| Righe restituite/s | 1.856.707 | 2.676.591 | 1.832.043 | 2.577.384 | 2.418.553 | 1,440× | 1,407× |
| Preparazione durevole e chiusura | 46,839 ms | 47,103 ms | 60,979 ms | 61,132 ms | 23,835 ms | 0,997× | 1,019× |
| Riapertura | 212,12 µs | 215,08 µs | 208,75 µs | 215,79 µs | 439,38 µs | 1,016× | 1,034× |
| Ciclo di query compreso oracolo | 31,492 ms | 22,586 ms | 31,827 ms | 23,394 ms | 24,691 ms | 0,717× | 0,732× |
| CPU del processo nel ciclo di query | 31,159 ms | 22,285 ms | 31,539 ms | 23,109 ms | 24,701 ms | 0,716× | 0,731× |
| Picco RSS prima delle query | 8,297 MiB | 8,438 MiB | 8,578 MiB | 8,672 MiB | 6,984 MiB | 1,019× | 1,015× |
| Picco RSS fino alla fine delle query | 10,391 MiB | 10,906 MiB | 10,641 MiB | 11,266 MiB | 9,125 MiB | 1,054× | 1,059× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 1,312 MiB | 0,902 MiB | 1,312 MiB | 0,902 MiB | 0,000 MiB | 0,688× | 0,688× |

### using-paged · 20.000 × 20.000 righe sorgente · 37.646 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 1.622,901 ms | 336,062 ms | 1.625,262 ms | 337,466 ms | 30,700 ms | 0,207× | 0,207× |
| Query calda P50 | 1.622,970 ms | 334,508 ms | 1.627,863 ms | 336,228 ms | 28,610 ms | 0,206× | 0,207× |
| Query calda P95 | 1.634,043 ms | 335,772 ms | 1.647,892 ms | 341,127 ms | 28,755 ms | 0,205× | 0,206× |
| Somma delle durate delle query | 8.130,873 ms | 1.675,699 ms | 8.176,087 ms | 1.691,658 ms | 144,645 ms | 0,206× | 0,207× |
| Righe restituite/s | 23.150 | 112.329 | 23.022 | 111.270 | 1.301.322 | 4,845× | 4,833× |
| Preparazione durevole e chiusura | 72,942 ms | 75,931 ms | 102,725 ms | 100,504 ms | 43,812 ms | 1,021× | 0,984× |
| Riapertura | 235,83 µs | 240,25 µs | 251,79 µs | 275,54 µs | 490,33 µs | 1,017× | 1,063× |
| Ciclo di query compreso oracolo | 8.139,509 ms | 1.684,115 ms | 8.184,760 ms | 1.700,429 ms | 153,449 ms | 0,207× | 0,208× |
| CPU del processo nel ciclo di query | 8.128,736 ms | 1.677,581 ms | 8.168,765 ms | 1.689,449 ms | 153,466 ms | 0,207× | 0,207× |
| Picco RSS prima delle query | 12,609 MiB | 12,734 MiB | 18,172 MiB | 18,375 MiB | 7,766 MiB | 1,012× | 1,009× |
| Picco RSS fino alla fine delle query | 26,828 MiB | 24,406 MiB | 30,922 MiB | 28,453 MiB | 21,156 MiB | 0,908× | 0,920× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 25,859 MiB | 24,473 MiB | 25,859 MiB | 24,473 MiB | 0,000 MiB | 0,946× | 0,946× |

### natural-paged · 20.000 × 20.000 righe sorgente · 18.823 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 297,199 ms | 96,420 ms | 296,609 ms | 97,186 ms | 22,726 ms | 0,324× | 0,328× |
| Query calda P50 | 294,632 ms | 94,924 ms | 295,343 ms | 96,653 ms | 20,739 ms | 0,322× | 0,326× |
| Query calda P95 | 297,146 ms | 95,197 ms | 296,265 ms | 97,006 ms | 21,313 ms | 0,321× | 0,328× |
| Somma delle durate delle query | 1.477,895 ms | 476,435 ms | 1.479,956 ms | 484,765 ms | 106,432 ms | 0,323× | 0,328× |
| Righe restituite/s | 63.682 | 197.540 | 63.593 | 194.146 | 884.272 | 3,098× | 3,053× |
| Preparazione durevole e chiusura | 72,542 ms | 74,726 ms | 99,265 ms | 98,992 ms | 44,792 ms | 1,016× | 1,034× |
| Riapertura | 248,67 µs | 237,08 µs | 247,12 µs | 246,29 µs | 448,67 µs | 1,065× | 1,020× |
| Ciclo di query compreso oracolo | 1.482,035 ms | 480,586 ms | 1.484,227 ms | 488,905 ms | 110,621 ms | 0,325× | 0,329× |
| CPU del processo nel ciclo di query | 1.475,040 ms | 474,799 ms | 1.476,625 ms | 483,037 ms | 110,637 ms | 0,322× | 0,327× |
| Picco RSS prima delle query | 12,594 MiB | 12,703 MiB | 18,156 MiB | 18,344 MiB | 7,766 MiB | 1,009× | 1,009× |
| Picco RSS fino alla fine delle query | 22,953 MiB | 20,547 MiB | 27,094 MiB | 24,688 MiB | 13,766 MiB | 0,896× | 0,913× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 16,504 MiB | 15,117 MiB | 16,504 MiB | 15,117 MiB | 0,000 MiB | 0,916× | 0,916× |

### on-small · 16 × 8 righe sorgente · 15 coppie risultanti

32 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 253,08 µs | 262,04 µs | 406,21 µs | 420,54 µs | 82,17 µs | 1,040× | 1,055× |
| Query calda P50 | 52,96 µs | 50,67 µs | 45,96 µs | 50,42 µs | 25,00 µs | 1,015× | 1,029× |
| Query calda P95 | 63,50 µs | 63,04 µs | 57,88 µs | 64,42 µs | 35,33 µs | 1,069× | 1,032× |
| Somma delle durate delle query | 1,951 ms | 1,955 ms | 1,862 ms | 2,111 ms | 918,33 µs | 1,022× | 1,067× |
| Righe restituite/s | 246.032 | 245.519 | 257.840 | 227.349 | 522.688 | 0,978× | 0,937× |
| Preparazione durevole e chiusura | 44,560 ms | 44,128 ms | 55,069 ms | 55,393 ms | 21,028 ms | 0,990× | 1,017× |
| Riapertura | 262,21 µs | 243,17 µs | 372,62 µs | 336,17 µs | 482,38 µs | 1,002× | 0,942× |
| Ciclo di query compreso oracolo | 1,986 ms | 1,988 ms | 1,890 ms | 2,145 ms | 954,71 µs | 1,022× | 1,066× |
| CPU del processo nel ciclo di query | 1,998 ms | 1,998 ms | 1,918 ms | 2,177 ms | 968,00 µs | 1,021× | 1,066× |
| Picco RSS prima delle query | 7,094 MiB | 7,188 MiB | 7,500 MiB | 7,844 MiB | 6,594 MiB | 1,013× | 1,046× |
| Picco RSS fino alla fine delle query | 7,828 MiB | 8,062 MiB | 8,328 MiB | 8,797 MiB | 6,781 MiB | 1,030× | 1,054× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |

### on-selective · 1.024 × 1.024 righe sorgente · 963 coppie risultanti

3 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 323,424 ms | 861,67 µs | 319,760 ms | 999,96 µs | 1,100 ms | 0,003× | 0,003× |
| Query calda P50 | 316,732 ms | 628,58 µs | 315,106 ms | 708,58 µs | 960,08 µs | 0,002× | 0,002× |
| Query calda P95 | 319,471 ms | 658,79 µs | 319,550 ms | 742,71 µs | 971,96 µs | 0,002× | 0,002× |
| Somma delle durate delle query | 958,473 ms | 2,140 ms | 955,555 ms | 2,449 ms | 3,023 ms | 0,002× | 0,003× |
| Righe restituite/s | 3.014 | 1.349.921 | 3.023 | 1.179.806 | 955.818 | 445,681× | 390,228× |
| Preparazione durevole e chiusura | 47,267 ms | 46,899 ms | 58,482 ms | 58,242 ms | 21,634 ms | 0,987× | 0,986× |
| Riapertura | 212,08 µs | 215,12 µs | 206,67 µs | 212,38 µs | 446,62 µs | 1,028× | 1,047× |
| Ciclo di query compreso oracolo | 958,604 ms | 2,274 ms | 955,685 ms | 2,582 ms | 3,153 ms | 0,002× | 0,003× |
| CPU del processo nel ciclo di query | 957,725 ms | 2,282 ms | 954,747 ms | 2,591 ms | 3,163 ms | 0,002× | 0,003× |
| Picco RSS prima delle query | 7,734 MiB | 7,844 MiB | 8,516 MiB | 8,641 MiB | 6,922 MiB | 1,016× | 1,015× |
| Picco RSS fino alla fine delle query | 8,500 MiB | 8,984 MiB | 9,375 MiB | 9,875 MiB | 7,344 MiB | 1,055× | 1,053× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,281 MiB | 0,000 MiB | 0,281 MiB | 0,000 MiB | 0,000 MiB | 0,000× | 0,000× |

### on-skew · 512 × 256 righe sorgente · 15.392 coppie risultanti

5 campioni di query in ogni osservazione accettata.

| Indicatore | Delta prima | Delta dopo | Consolidato prima | Consolidato dopo | Riferimento | Delta dopo/prima | Consolidato dopo/prima |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Prima chiamata | 36,108 ms | 3,925 ms | 36,105 ms | 3,889 ms | 5,822 ms | 0,109× | 0,110× |
| Query calda P50 | 35,167 ms | 3,227 ms | 35,364 ms | 3,234 ms | 5,238 ms | 0,091× | 0,091× |
| Query calda P95 | 36,600 ms | 3,301 ms | 35,787 ms | 3,293 ms | 5,256 ms | 0,090× | 0,092× |
| Somma delle durate delle query | 179,155 ms | 16,947 ms | 177,519 ms | 16,960 ms | 27,002 ms | 0,094× | 0,096× |
| Righe restituite/s | 429.573 | 4.541.106 | 433.531 | 4.537.725 | 2.850.111 | 10,658× | 10,447× |
| Preparazione durevole e chiusura | 43,835 ms | 42,934 ms | 55,762 ms | 55,351 ms | 21,963 ms | 1,005× | 0,979× |
| Riapertura | 206,79 µs | 215,25 µs | 216,88 µs | 213,58 µs | 436,33 µs | 1,041× | 1,023× |
| Ciclo di query compreso oracolo | 182,464 ms | 20,136 ms | 180,824 ms | 20,171 ms | 30,256 ms | 0,110× | 0,112× |
| CPU del processo nel ciclo di query | 182,209 ms | 19,949 ms | 180,593 ms | 20,026 ms | 30,266 ms | 0,109× | 0,111× |
| Picco RSS prima delle query | 7,641 MiB | 7,812 MiB | 8,297 MiB | 8,438 MiB | 6,844 MiB | 1,022× | 1,017× |
| Picco RSS fino alla fine delle query | 11,453 MiB | 12,016 MiB | 11,812 MiB | 12,375 MiB | 11,047 MiB | 1,049× | 1,048× |
| Byte letti attribuiti al processo | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | 0,000 MiB | — | — |
| Byte scritti attribuiti al processo | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,605 MiB | 0,000 MiB | 1,000× | 1,000× |

