# Risultati delle misure native V3

## Metodo e lettura delle tabelle

Verifica indipendente completata sui dati grezzi, inclusi oracoli esatti, ordine delle coppie, impronte, dimensioni e ricostruzione delle metriche CSV.

- Apple M4, ProductName: macOS ProductVersion: 27.3 BuildVersion: 26C62, configurazione Release nativa.
- Scala principale con 85 osservazioni in processi con fixture nuove, transazioni durevoli e checkpoint del riferimento. Le letture ripetute aggregano cinque interrogazioni dopo la prima.
- Sorgente precedente SHA-256 `64e956ca95f3d0c4d838cc637efa74902010a6c7486b332881d5d68f4c832c42`.
- Sorgente candidato SHA-256 `bf597aab142e80739f0fe7e946d3d2b9b601d74cb3f7d75a0a3116ce10816b81`.
- Tempi di fase in ns convertiti in unità leggibili. Memoria RSS e spazio espresso in unità binarie.
- Prima e dopo sono le mediane delle osservazioni. C/P è la mediana dei singoli rapporti appaiati candidato/precedente. R/C è la mediana appaiata riferimento/candidato. Per tempi e memoria, C/P inferiore a 1 indica riduzione e R/C superiore a 1 indica vantaggio di GlifiStore.
- L'intervallo tra parentesi quadre rappresenta minimo e massimo osservati dei rapporti appaiati. ↓ tutte le coppie inferiori a 1, ↑ tutte superiori, ≈ intervallo che comprende 1, = rapporti esattamente pari a 1. L'intervallo descrive esclusivamente i rapporti osservati nelle coppie misurate.
- Un trattino indica una misura inapplicabile al profilo. Le cifre nelle tabelle sono arrotondate, i CSV conservano la precisione originale.

## Sintesi delle misure

Carico massimo misurato di **1.000.000 righe × 30 colonne**.

- Delta 1.000.000 × 30, COUNT iniziale passa da 50,17 ms a 114,50 µs. Accelerazione appaiata 438,2× e miglioramento in tutte le coppie.
- Consolidato 1.000.000 × 30, COUNT iniziale passa da 43,71 ms a 123,58 µs. Accelerazione appaiata 354,4× e miglioramento in tutte le coppie.
- Delta 1.000.000 × 30, Finestra ordinata iniziale passa da 2,34 ms a 194,58 µs. Accelerazione appaiata 11,769× e miglioramento in tutte le coppie.
- Consolidato 1.000.000 × 30, Finestra ordinata iniziale passa da 2,75 ms a 670,50 µs. Accelerazione appaiata 4,085× e miglioramento in tutte le coppie.
- Consolidato 1.000.000 × 30, Apertura iniziale passa da 28,26 ms a 37,28 ms. Regressione appaiata 1,243× con tutti i rapporti superiori a 1,10×.
- Consolidato 1.000.000 × 30, COUNT ripetuto passa da 1,08 µs a 1,25 µs. Regressione appaiata 1,201× con tutti i rapporti superiori a 1,10×.
- Delta 1.000.000 × 30, Picco RSS: 13,34 MiB → 13,42 MiB, riferimento 11,72 MiB, C/P 1,011×.
- Delta 1.000.000 × 30, File principale: 354,98 MiB → 354,98 MiB, riferimento 89,72 MiB, C/P 1,000×.
- Consolidato 1.000.000 × 30, Picco RSS: 14,27 MiB → 14,16 MiB, riferimento 11,72 MiB, C/P 0,996×.
- Consolidato 1.000.000 × 30, File principale: 743,92 MiB → 743,92 MiB, riferimento 89,72 MiB, C/P 1,000×.

### Divari di latenza rispetto al riferimento

- Delta 1.000.000 × 30, COUNT per gruppo ripetuto: GlifiStore 71.095,7× più veloce nella mediana appaiata.
- Consolidato 1.000.000 × 30, COUNT per gruppo ripetuto: GlifiStore 62.500,4× più veloce nella mediana appaiata.
- Delta 1.000.000 × 30, SUM filtrata ripetuta: GlifiStore 35.191,6× più veloce nella mediana appaiata.
- Delta 1.000.000 × 30, Commit e checkpoint: il riferimento è 9,401× più veloce nella mediana appaiata.
- Consolidato 1.000.000 × 30, Commit e checkpoint: il riferimento è 9,334× più veloce nella mediana appaiata.
- Delta 1.000.000 × 30, Riapertura: il riferimento è 5,815× più veloce nella mediana appaiata.

### Scarti sui carichi di ammissione

- Consolidato 10.000 × 3, COUNT ripetuto, 1,08 µs → 2,83 µs. Tutte le coppie oltre +10%, C/P **2,300× [1,200× – 2,616×]** ↑.
- Consolidato 256 × 30, Riapertura, 2,68 ms → 4,35 ms. Tutte le coppie oltre +10%, C/P **1,343× [1,290× – 2,928×]** ↑.
- Consolidato 1.000 × 30, Ricerca puntuale ripetuta, 2,12 µs → 2,58 µs. Tutte le coppie oltre +10%, C/P **1,240× [1,135× – 1,745×]** ↑.
- Consolidato 512 × 3, Riapertura, 2,88 ms → 3,86 ms. Intervallo comprende 1, C/P 1,629× [0,808× – 1,830×] ≈.
- Delta 10.000 × 3, COUNT per gruppo ripetuto, 3,17 µs → 5,12 µs. Intervallo comprende 1, C/P 1,598× [0,948× – 1,901×] ≈.
- Delta 1.000 × 3, COUNT per gruppo ripetuto, 3,50 µs → 4,83 µs. Intervallo comprende 1, C/P 1,329× [0,558× – 1,566×] ≈.

### Finestra e COUNT nei controlli isolati

- Delta, prima finestra sul proprietario vivo, 1,93 ms → 321,75 µs. C/P **0,167× [0,155× – 0,256×]** ↓.
- Delta, prima finestra dopo riapertura, 16,66 ms → 15,16 ms. C/P **0,917× [0,902× – 0,920×]** ↓.
- Delta, seconda finestra disgiunta dopo riapertura, 16,56 ms → 190,38 µs. C/P **0,012× [0,011× – 0,012×]** ↓.
- Delta, primo count dopo finestra sul proprietario vivo, 4,69 ms → 42,67 µs. C/P **0,009× [0,008× – 0,014×]** ↓.
- Delta, count come prima lettura del nuovo proprietario, 4,58 ms → 4,06 ms. C/P **0,893× [0,840× – 0,951×]** ↓.
- Consolidato, prima finestra sul proprietario vivo, 2,27 ms → 611,12 µs. C/P **0,271× [0,264× – 0,276×]** ↓.
- Consolidato, prima finestra dopo riapertura, 27,20 ms → 26,58 ms. C/P **0,970× [0,968× – 0,988×]** ↓.
- Consolidato, seconda finestra disgiunta dopo riapertura, 26,95 ms → 621,96 µs. C/P **0,023× [0,023× – 0,024×]** ↓.
- Consolidato, primo count dopo finestra sul proprietario vivo, 4,65 ms → 49,25 µs. C/P **0,011× [0,010× – 0,013×]** ↓.
- Consolidato, count come prima lettura del nuovo proprietario, 4,59 ms → 4,08 ms. C/P **0,892× [0,868× – 0,912×]** ↓.

## Scala completa, confronto con il riferimento

### 1.000 righe × 3 colonne (5 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 27,89 ms → 24,66 ms | 0,893× [0,812× – 1,094×] ≈ | 0,381× | 23,33 ms → 24,69 ms | 1,054× [0,884× – 1,215×] ≈ | 0,382× | 9,39 ms |
| Caricamento SQL | 1,27 ms → 935,88 µs | **0,834× [0,648× – 0,983×]** ↓ | 0,546× | 1,12 ms → 907,50 µs | **0,813× [0,685× – 0,863×]** ↓ | 0,584× | 512,92 µs |
| Commit e checkpoint | 17,70 ms → 16,10 ms | 0,910× [0,849× – 1,072×] ≈ | 0,645× | 16,85 ms → 16,27 ms | 0,950× [0,850× – 1,081×] ≈ | 0,752× | 11,52 ms |
| Consolidamento | — | — | — | 17,86 ms → 17,98 ms | 1,000× [0,840× – 1,177×] ≈ | — | — |
| Rollback | 49,12 µs → 47,12 µs | 0,997× [0,959× – 1,064×] ≈ | 0,354× | 51,83 µs → 51,83 µs | 1,115× [0,875× – 1,311×] ≈ | 0,305× | 16,75 µs |
| Riapertura | 4,20 ms → 3,80 ms | 1,032× [0,852× – 1,469×] ≈ | 0,207× | 4,20 ms → 4,38 ms | 1,043× [0,352× – 1,139×] ≈ | 0,178× | 795,62 µs |
| COUNT iniziale | 143,88 µs → 85,00 µs | **0,505× [0,484× – 0,662×]** ↓ | 0,207× | 164,46 µs → 83,92 µs | **0,584× [0,351× – 0,706×]** ↓ | 0,184× | 17,33 µs |
| COUNT ripetuto | 1,50 µs → 1,25 µs | 0,875× [0,666× – 1,208×] ≈ | 2,999× | 1,42 µs → 1,38 µs | 1,114× [0,715× – 1,444×] ≈ | 2,834× | 4,08 µs |
| SUM filtrata iniziale | 148,33 µs → 168,21 µs | 1,011× [0,951× – 1,159×] ≈ | 0,312× | 190,08 µs → 206,79 µs | 1,097× [0,782× – 1,108×] ≈ | 0,246× | 50,12 µs |
| SUM filtrata ripetuta | 2,00 µs → 2,29 µs | 0,980× [0,916× – 2,256×] ≈ | 17,751× | 1,79 µs → 2,42 µs | 1,414× [1,000× – 1,431×] ≈ | 15,163× | 35,38 µs |
| COUNT per gruppo iniziale | 250,33 µs → 286,54 µs | 1,019× [0,963× – 1,222×] ≈ | 0,621× | 274,17 µs → 320,71 µs | 1,156× [0,987× – 1,203×] ≈ | 0,553× | 157,71 µs |
| COUNT per gruppo ripetuto | 4,83 µs → 3,96 µs | 0,965× [0,633× – 1,200×] ≈ | 32,752× | 5,12 µs → 4,58 µs | 1,073× [0,535× – 1,467×] ≈ | 31,434× | 135,83 µs |
| Ricerca puntuale iniziale | 56,71 µs → 59,42 µs | 1,035× [0,992× – 1,159×] ≈ | 0,155× | 82,67 µs → 98,71 µs | **1,117× [1,024× – 1,281×]** ↑ | 0,099× | 9,83 µs |
| Ricerca puntuale ripetuta | 1,46 µs → 1,75 µs | 1,035× [0,935× – 1,199×] ≈ | 2,954× | 1,33 µs → 1,67 µs | 1,251× [0,999× – 1,515×] ≈ | 2,955× | 4,54 µs |
| Finestra ordinata iniziale | 158,29 µs → 82,17 µs | **0,481× [0,434× – 0,608×]** ↓ | 0,517× | 208,33 µs → 135,58 µs | **0,588× [0,528× – 0,684×]** ↓ | 0,324× | 38,29 µs |
| Finestra ordinata ripetuta | 10,83 µs → 12,38 µs | 1,000× [0,839× – 1,201×] ≈ | 2,519× | 10,83 µs → 13,79 µs | **1,195× [1,012× – 1,843×]** ↑ | 2,190× | 30,21 µs |
| Equi-JOIN iniziale | 228,58 µs → 86,88 µs | **0,425× [0,352× – 0,522×]** ↓ | 0,425× | 385,58 µs → 78,67 µs | **0,204× [0,195× – 0,269×]** ↓ | 0,470× | 36,96 µs |
| Equi-JOIN ripetuta | 18,17 µs → 22,83 µs | 1,092× [0,910× – 1,316×] ≈ | 0,858× | 18,21 µs → 21,88 µs | 1,215× [0,807× – 1,419×] ≈ | 0,842× | 17,04 µs |
| Picco RSS | 8,19 MiB → 8,31 MiB | **1,017× [1,010× – 1,023×]** ↑ | 0,816× | 8,61 MiB → 8,67 MiB | 1,007× [0,989× – 1,042×] ≈ | 0,780× | 6,78 MiB |
| File principale | 352,00 KiB → 352,00 KiB | 1,000× [1,000× – 1,000×] = | 0,057× | 656,00 KiB → 656,00 KiB | 1,000× [1,000× – 1,000×] = | 0,030× | 20,00 KiB |
| Spazio allocato | 352,00 KiB → 352,00 KiB | 1,000× [1,000× – 1,000×] = | 0,057× | 656,00 KiB → 656,00 KiB | 1,000× [1,000× – 1,000×] = | 0,030× | 20,00 KiB |

### 10.000 righe × 3 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 24,96 ms → 25,08 ms | 1,005× [0,890× – 1,060×] ≈ | 0,312× | 26,83 ms → 26,11 ms | 0,964× [0,914× – 1,190×] ≈ | 0,322× | 8,40 ms |
| Caricamento SQL | 6,06 ms → 3,06 ms | **0,522× [0,426× – 0,580×]** ↓ | 1,554× | 5,29 ms → 2,94 ms | **0,556× [0,523× – 0,681×]** ↓ | 1,599× | 4,70 ms |
| Commit e checkpoint | 24,04 ms → 20,09 ms | 0,797× [0,774× – 1,105×] ≈ | 0,479× | 20,00 ms → 21,71 ms | 1,016× [0,982× – 1,138×] ≈ | 0,423× | 9,18 ms |
| Consolidamento | — | — | — | 26,98 ms → 25,69 ms | **0,965× [0,823× – 0,987×]** ↓ | — | — |
| Rollback | 41,54 µs → 39,33 µs | 0,939× [0,932× – 1,089×] ≈ | 0,844× | 39,58 µs → 37,54 µs | 1,022× [0,883× – 1,030×] ≈ | 0,870× | 32,67 µs |
| Riapertura | 3,96 ms → 4,39 ms | 0,991× [0,950× – 1,143×] ≈ | 0,180× | 4,31 ms → 4,22 ms | 0,986× [0,966× – 1,274×] ≈ | 0,179× | 754,00 µs |
| COUNT iniziale | 522,29 µs → 76,75 µs | **0,147× [0,110× – 0,152×]** ↓ | 0,210× | 510,46 µs → 74,58 µs | **0,146× [0,138× – 0,147×]** ↓ | 0,222× | 16,08 µs |
| COUNT ripetuto | 1,42 µs → 1,00 µs | **0,706× [0,579× – 0,849×]** ↓ | 4,750× | 1,46 µs → 2,67 µs | 2,389× [0,772× – 2,559×] ≈ | 1,672× | 4,54 µs |
| SUM filtrata iniziale | 999,25 µs → 940,96 µs | **0,942× [0,821× – 0,964×]** ↓ | 0,328× | 1,15 ms → 1,06 ms | **0,943× [0,924× – 0,946×]** ↓ | 0,290× | 309,25 µs |
| SUM filtrata ripetuta | 1,75 µs → 1,62 µs | 0,905× [0,867× – 1,051×] ≈ | 184,1× | 1,62 µs → 1,67 µs | 1,025× [0,950× – 1,189×] ≈ | 178,7× | 299,12 µs |
| COUNT per gruppo iniziale | 1,80 ms → 1,78 ms | **0,987× [0,760× – 0,990×]** ↓ | 0,781× | 1,90 ms → 1,84 ms | **0,967× [0,936× – 0,978×]** ↓ | 0,739× | 1,38 ms |
| COUNT per gruppo ripetuto | 3,25 µs → 3,21 µs | 0,987× [0,951× – 1,358×] ≈ | 391,8× | 2,79 µs → 3,62 µs | **1,273× [1,088× – 1,776×]** ↑ | 353,5× | 1,28 ms |
| Ricerca puntuale iniziale | 50,38 µs → 55,46 µs | 1,069× [0,944× – 1,109×] ≈ | 0,167× | 81,58 µs → 78,62 µs | 0,960× [0,959× – 1,061×] ≈ | 0,114× | 9,00 µs |
| Ricerca puntuale ripetuta | 1,33 µs → 1,25 µs | 0,906× [0,732× – 1,200×] ≈ | 3,366× | 1,25 µs → 1,21 µs | **0,965× [0,943× – 0,967×]** ↓ | 3,481× | 4,33 µs |
| Finestra ordinata iniziale | 970,25 µs → 71,62 µs | **0,073× [0,067× – 0,076×]** ↓ | 0,554× | 1,20 ms → 98,00 µs | **0,082× [0,081× – 0,090×]** ↓ | 0,412× | 40,33 µs |
| Finestra ordinata ripetuta | 11,21 µs → 8,88 µs | **0,770× [0,728× – 0,804×]** ↓ | 3,290× | 9,92 µs → 8,54 µs | 0,861× [0,637× – 1,191×] ≈ | 3,278× | 28,38 µs |
| Equi-JOIN iniziale | 297,42 µs → 66,29 µs | **0,223× [0,211× – 0,229×]** ↓ | 0,560× | 310,17 µs → 64,17 µs | **0,207× [0,188× – 0,247×]** ↓ | 0,586× | 36,38 µs |
| Equi-JOIN ripetuta | 15,75 µs → 15,96 µs | 1,030× [0,749× – 1,063×] ≈ | 1,031× | 16,50 µs → 15,21 µs | 0,968× [0,922× – 1,028×] ≈ | 1,079× | 16,42 µs |
| Picco RSS | 9,95 MiB → 10,00 MiB | 1,003× [1,000× – 1,011×] ≈ | 0,725× | 11,89 MiB → 11,95 MiB | **1,001× [1,001× – 1,005×]** ↑ | 0,604× | 7,22 MiB |
| File principale | 1,41 MiB → 1,41 MiB | 1,000× [1,000× – 1,000×] = | 0,086× | 3,09 MiB → 3,09 MiB | 1,000× [1,000× – 1,000×] = | 0,039× | 124,00 KiB |
| Spazio allocato | 1,41 MiB → 1,41 MiB | 1,000× [1,000× – 1,000×] = | 0,086× | 3,09 MiB → 3,09 MiB | 1,000× [1,000× – 1,000×] = | 0,039× | 124,00 KiB |

### 10.000 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 23,72 ms → 26,90 ms | 1,146× [0,987× – 1,166×] ≈ | 0,329× | 25,12 ms → 26,63 ms | **1,039× [1,025× – 1,277×]** ↑ | 0,349× | 9,10 ms |
| Caricamento SQL | 42,82 ms → 30,16 ms | **0,695× [0,693× – 0,728×]** ↓ | 0,981× | 43,49 ms → 30,47 ms | **0,692× [0,686× – 0,716×]** ↓ | 0,968× | 29,48 ms |
| Commit e checkpoint | 27,01 ms → 27,44 ms | 1,016× [0,933× – 1,024×] ≈ | 0,519× | 26,33 ms → 26,55 ms | **1,008× [1,004× – 1,033×]** ↑ | 0,515× | 13,55 ms |
| Consolidamento | — | — | — | 49,12 ms → 38,07 ms | **0,787× [0,775× – 0,814×]** ↓ | — | — |
| Rollback | 48,67 µs → 53,04 µs | 1,008× [0,998× – 1,128×] ≈ | 0,350× | 54,71 µs → 51,62 µs | 0,944× [0,874× – 1,013×] ≈ | 0,323× | 17,12 µs |
| Riapertura | 3,81 ms → 4,35 ms | 1,040× [0,986× – 1,140×] ≈ | 0,186× | 4,68 ms → 4,85 ms | 0,992× [0,833× – 1,352×] ≈ | 0,167× | 810,04 µs |
| COUNT iniziale | 517,83 µs → 92,58 µs | **0,176× [0,157× – 0,180×]** ↓ | 0,366× | 526,17 µs → 101,46 µs | **0,195× [0,187× – 0,195×]** ↓ | 0,319× | 31,62 µs |
| COUNT ripetuto | 1,12 µs → 959,00 ns | **0,815× [0,784× – 0,885×]** ↓ | 13,425× | 1,00 µs → 1,50 µs | **1,500× [1,305× – 2,193×]** ↑ | 8,861× | 13,17 µs |
| SUM filtrata iniziale | 1,60 ms → 1,47 ms | **0,920× [0,905× – 0,956×]** ↓ | 0,227× | 1,17 ms → 1,08 ms | **0,938× [0,925× – 0,956×]** ↓ | 0,309× | 331,71 µs |
| SUM filtrata ripetuta | 1,67 µs → 1,67 µs | 1,026× [0,822× – 1,111×] ≈ | 189,2× | 1,62 µs → 1,71 µs | **1,050× [1,026× – 1,051×]** ↑ | 185,1× | 315,75 µs |
| COUNT per gruppo iniziale | 2,33 ms → 2,31 ms | 0,970× [0,960× – 1,066×] ≈ | 0,581× | 1,90 ms → 1,85 ms | **0,973× [0,971× – 0,981×]** ↓ | 0,726× | 1,34 ms |
| COUNT per gruppo ripetuto | 2,79 µs → 2,67 µs | 1,016× [0,940× – 1,280×] ≈ | 487,8× | 3,12 µs → 3,58 µs | **1,102× [1,062× – 1,933×]** ↑ | 361,4× | 1,30 ms |
| Ricerca puntuale iniziale | 55,58 µs → 58,62 µs | **1,051× [1,038× – 1,140×]** ↑ | 0,539× | 232,75 µs → 238,83 µs | 0,999× [0,997× – 1,032×] ≈ | 0,131× | 31,33 µs |
| Ricerca puntuale ripetuta | 2,12 µs → 2,79 µs | 1,313× [0,943× – 1,400×] ≈ | 7,674× | 2,17 µs → 2,17 µs | 0,981× [0,980× – 1,173×] ≈ | 9,883× | 20,88 µs |
| Finestra ordinata iniziale | 1,56 ms → 172,00 µs | **0,110× [0,109× – 0,120×]** ↓ | 0,916× | 2,85 ms → 407,71 µs | **0,140× [0,139× – 0,149×]** ↓ | 0,397× | 157,62 µs |
| Finestra ordinata ripetuta | 31,88 µs → 33,58 µs | 1,014× [0,949× – 1,144×] ≈ | 3,955× | 33,25 µs → 32,00 µs | 0,947× [0,941× – 1,009×] ≈ | 4,092× | 132,83 µs |
| Equi-JOIN iniziale | 65,62 µs → 67,62 µs | **1,046× [1,024× – 1,065×]** ↑ | 0,522× | 66,75 µs → 65,08 µs | 0,965× [0,941× – 1,197×] ≈ | 0,561× | 36,50 µs |
| Equi-JOIN ripetuta | 18,46 µs → 15,46 µs | **0,852× [0,837× – 0,922×]** ↓ | 1,138× | 17,04 µs → 14,54 µs | **0,866× [0,745× – 0,975×]** ↓ | 1,257× | 18,54 µs |
| Picco RSS | 17,50 MiB → 17,66 MiB | **1,009× [1,009× – 1,015×]** ↑ | 0,485× | 18,59 MiB → 18,75 MiB | **1,005× [1,004× – 1,015×]** ↑ | 0,462× | 8,66 MiB |
| File principale | 3,78 MiB → 3,78 MiB | 1,000× [1,000× – 1,000×] = | 0,237× | 8,00 MiB → 8,00 MiB | 1,000× [1,000× – 1,000×] = | 0,112× | 916,00 KiB |
| Spazio allocato | 3,78 MiB → 3,78 MiB | 1,000× [1,000× – 1,000×] = | 0,237× | 8,00 MiB → 8,00 MiB | 1,000× [1,000× – 1,000×] = | 0,112× | 916,00 KiB |

### 100.000 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 24,35 ms → 28,00 ms | **1,117× [1,094× – 1,150×]** ↑ | 0,374× | 26,83 ms → 27,20 ms | **1,014× [1,003× – 1,117×]** ↑ | 0,405× | 10,46 ms |
| Caricamento SQL | 435,27 ms → 291,98 ms | **0,671× [0,670× – 0,681×]** ↓ | 1,095× | 421,85 ms → 300,97 ms | **0,714× [0,691× – 0,727×]** ↓ | 1,057× | 319,79 ms |
| Commit e checkpoint | 133,02 ms → 128,63 ms | **0,967× [0,937× – 0,995×]** ↓ | 0,264× | 127,84 ms → 131,71 ms | **1,033× [1,030× – 1,207×]** ↑ | 0,254× | 34,01 ms |
| Consolidamento | — | — | — | 335,40 ms → 232,67 ms | **0,691× [0,676× – 0,710×]** ↓ | — | — |
| Rollback | 64,88 µs → 67,88 µs | 1,040× [0,999× – 1,073×] ≈ | 0,382× | 66,08 µs → 60,83 µs | 0,894× [0,880× – 1,108×] ≈ | 0,447× | 25,96 µs |
| Riapertura | 5,53 ms → 5,42 ms | 0,979× [0,847× – 1,122×] ≈ | 0,168× | 5,21 ms → 4,98 ms | 0,979× [0,942× – 1,123×] ≈ | 0,183× | 912,00 µs |
| COUNT iniziale | 4,74 ms → 106,29 µs | **0,022× [0,022× – 0,023×]** ↓ | 23,049× | 4,46 ms → 109,83 µs | **0,025× [0,023× – 0,027×]** ↓ | 22,143× | 2,49 ms |
| COUNT ripetuto | 1,08 µs → 1,25 µs | 1,153× [0,764× – 1,241×] ≈ | 1.527,7× | 1,04 µs → 1,42 µs | 1,417× [0,999× – 2,682×] ≈ | 1.347,6× | 1,93 ms |
| SUM filtrata iniziale | 17,27 ms → 16,44 ms | **0,931× [0,928× – 0,962×]** ↓ | 0,326× | 11,82 ms → 11,04 ms | **0,934× [0,906× – 0,971×]** ↓ | 0,482× | 5,25 ms |
| SUM filtrata ripetuta | 1,71 µs → 1,67 µs | 1,071× [0,976× – 1,081×] ≈ | 3.113,7× | 1,88 µs → 1,79 µs | 0,954× [0,651× – 1,022×] ≈ | 2.898,1× | 5,23 ms |
| COUNT per gruppo iniziale | 16,60 ms → 15,72 ms | **0,920× [0,910× – 0,960×]** ↓ | 1,278× | 11,78 ms → 10,61 ms | **0,928× [0,901× – 0,933×]** ↓ | 1,880× | 20,03 ms |
| COUNT per gruppo ripetuto | 2,83 µs → 3,21 µs | **1,116× [1,030× – 1,438×]** ↑ | 6.224,4× | 2,96 µs → 3,62 µs | **1,290× [1,183× – 1,426×]** ↑ | 5.522,8× | 19,97 ms |
| Ricerca puntuale iniziale | 69,88 µs → 71,33 µs | 1,026× [0,917× – 1,048×] ≈ | 0,853× | 274,92 µs → 279,38 µs | 1,016× [0,974× – 1,076×] ≈ | 0,214× | 62,08 µs |
| Ricerca puntuale ripetuta | 2,25 µs → 2,50 µs | 1,111× [0,928× – 1,327×] ≈ | 8,533× | 2,12 µs → 4,33 µs | **2,039× [1,273× – 2,160×]** ↑ | 4,923× | 21,42 µs |
| Finestra ordinata iniziale | 1,78 ms → 191,04 µs | **0,108× [0,106× – 0,151×]** ↓ | 0,902× | 2,00 ms → 454,67 µs | **0,227× [0,210× – 0,249×]** ↓ | 0,387× | 170,54 µs |
| Finestra ordinata ripetuta | 33,29 µs → 32,58 µs | 0,979× [0,902× – 1,019×] ≈ | 4,299× | 31,92 µs → 32,25 µs | **1,014× [1,010× – 1,017×]** ↑ | 4,344× | 140,08 µs |
| Equi-JOIN iniziale | 70,00 µs → 69,04 µs | 0,986× [0,859× – 1,053×] ≈ | 0,574× | 71,83 µs → 70,00 µs | **0,951× [0,940× – 0,995×]** ↓ | 0,571× | 40,83 µs |
| Equi-JOIN ripetuta | 15,50 µs → 15,50 µs | 0,956× [0,894× – 1,000×] ≈ | 1,180× | 18,58 µs → 15,67 µs | **0,832× [0,817× – 0,924×]** ↓ | 1,184× | 18,54 µs |
| Picco RSS | 13,23 MiB → 13,42 MiB | **1,014× [1,008× – 1,014×]** ↑ | 0,860× | 14,09 MiB → 14,12 MiB | 1,002× [1,000× – 1,010×] ≈ | 0,817× | 11,55 MiB |
| File principale | 35,67 MiB → 35,67 MiB | 1,000× [1,000× – 1,000×] = | 0,251× | 74,72 MiB → 74,72 MiB | 1,000× [1,000× – 1,000×] = | 0,120× | 8,97 MiB |
| Spazio allocato | 35,67 MiB → 35,67 MiB | 1,000× [1,000× – 1,000×] = | 0,251× | 74,72 MiB → 74,72 MiB | 1,000× [1,000× – 1,000×] = | 0,120× | 8,97 MiB |

### 1.000.000 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 32,97 ms → 30,13 ms | 0,914× [0,756× – 1,334×] ≈ | 0,491× | 28,26 ms → 37,28 ms | **1,243× [1,163× – 1,319×]** ↑ | 0,422× | 15,70 ms |
| Caricamento SQL | 4,15 s → 2,85 s | **0,686× [0,683× – 0,687×]** ↓ | 1,121× | 4,17 s → 2,90 s | **0,697× [0,685× – 0,730×]** ↓ | 1,091× | 3,18 s |
| Commit e checkpoint | 1,19 s → 1,16 s | 0,979× [0,978× – 1,039×] ≈ | 0,106× | 1,15 s → 1,15 s | **0,996× [0,981× – 0,997×]** ↓ | 0,107× | 122,88 ms |
| Consolidamento | — | — | — | 3,25 s → 2,22 s | **0,673× [0,669× – 0,702×]** ↓ | — | — |
| Rollback | 65,54 µs → 68,33 µs | 0,986× [0,801× – 1,061×] ≈ | 0,446× | 67,04 µs → 71,38 µs | 1,055× [0,845× – 1,080×] ≈ | 0,353× | 25,54 µs |
| Riapertura | 5,01 ms → 5,96 ms | 1,065× [0,709× – 1,850×] ≈ | 0,172× | 4,44 ms → 5,05 ms | 1,138× [0,872× – 1,154×] ≈ | 0,205× | 1,09 ms |
| COUNT iniziale | 50,17 ms → 114,50 µs | **0,002× [0,002× – 0,002×]** ↓ | 213,9× | 43,71 ms → 123,58 µs | **0,003× [0,003× – 0,003×]** ↓ | 198,3× | 24,50 ms |
| COUNT ripetuto | 1,08 µs → 1,21 µs | 1,071× [1,000× – 1,115×] ≈ | 19.592,7× | 1,08 µs → 1,25 µs | **1,201× [1,154× – 1,214×]** ↑ | 18.934,4× | 23,67 ms |
| SUM filtrata iniziale | 169,94 ms → 153,10 ms | **0,916× [0,865× – 0,941×]** ↓ | 0,394× | 114,19 ms → 114,84 ms | 1,007× [0,930× – 1,068×] ≈ | 0,521× | 60,09 ms |
| SUM filtrata ripetuta | 1,62 µs → 1,71 µs | **1,051× [1,026× – 1,080×]** ↑ | 35.191,6× | 1,67 µs → 1,75 µs | 1,075× [0,875× – 1,109×] ≈ | 34.543,3× | 60,11 ms |
| COUNT per gruppo iniziale | 173,77 ms → 156,24 ms | **0,907× [0,860× – 0,956×]** ↓ | 1,355× | 120,50 ms → 118,31 ms | **0,944× [0,831× – 0,982×]** ↓ | 1,790× | 211,77 ms |
| COUNT per gruppo ripetuto | 2,71 µs → 3,00 µs | 1,015× [1,000× – 1,385×] ≈ | 71.095,7× | 2,92 µs → 3,38 µs | 1,209× [0,864× – 1,229×] ≈ | 62.500,4× | 213,29 ms |
| Ricerca puntuale iniziale | 94,38 µs → 93,54 µs | 0,955× [0,755× – 1,043×] ≈ | 0,921× | 300,83 µs → 306,46 µs | 0,990× [0,851× – 1,019×] ≈ | 0,270× | 84,88 µs |
| Ricerca puntuale ripetuta | 2,17 µs → 2,25 µs | **1,020× [1,019× – 2,000×]** ↑ | 9,500× | 2,08 µs → 2,38 µs | **1,061× [1,056× – 1,300×]** ↑ | 9,537× | 21,38 µs |
| Finestra ordinata iniziale | 2,34 ms → 194,58 µs | **0,085× [0,079× – 0,085×]** ↓ | 0,891× | 2,75 ms → 670,50 µs | **0,245× [0,229× – 0,259×]** ↓ | 0,250× | 173,42 µs |
| Finestra ordinata ripetuta | 34,42 µs → 33,83 µs | 0,999× [0,928× – 1,061×] ≈ | 4,065× | 32,46 µs → 33,96 µs | 1,050× [0,982× – 1,058×] ≈ | 4,055× | 137,54 µs |
| Equi-JOIN iniziale | 73,33 µs → 69,96 µs | 1,006× [0,808× – 1,038×] ≈ | 0,604× | 76,88 µs → 70,17 µs | **0,913× [0,791× – 0,962×]** ↓ | 0,622× | 42,25 µs |
| Equi-JOIN ripetuta | 16,29 µs → 15,67 µs | 0,940× [0,880× – 1,053×] ≈ | 1,168× | 16,92 µs → 16,29 µs | 0,985× [0,936× – 1,037×] ≈ | 1,105× | 18,00 µs |
| Picco RSS | 13,34 MiB → 13,42 MiB | 1,011× [0,992× – 1,012×] ≈ | 0,878× | 14,27 MiB → 14,16 MiB | 0,996× [0,992× – 1,001×] ≈ | 0,828× | 11,72 MiB |
| File principale | 354,98 MiB → 354,98 MiB | 1,000× [1,000× – 1,000×] = | 0,253× | 743,92 MiB → 743,92 MiB | 1,000× [1,000× – 1,000×] = | 0,121× | 89,72 MiB |
| Spazio allocato | 368,11 MiB → 368,11 MiB | 1,000× [1,000× – 1,000×] = | 0,261× | 752,11 MiB → 752,11 MiB | 1,000× [1,000× – 1,000×] = | 0,128× | 96,06 MiB |

## Controlli aggiuntivi di ammissione su piccoli carichi

### 256 righe × 3 colonne (5 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 25,05 ms → 23,84 ms | 0,913× [0,696× – 1,112×] ≈ | 0,456× | 23,81 ms → 24,01 ms | 1,043× [0,953× – 1,211×] ≈ | 0,440× | 10,15 ms |
| Caricamento SQL | 736,96 µs → 732,88 µs | 1,006× [0,991× – 2,288×] ≈ | 0,250× | 817,21 µs → 800,21 µs | 1,050× [0,780× – 1,072×] ≈ | 0,226× | 184,83 µs |
| Commit e checkpoint | 15,23 ms → 14,22 ms | 0,947× [0,585× – 1,089×] ≈ | 0,450× | 16,23 ms → 16,28 ms | 1,055× [0,764× – 1,288×] ≈ | 0,405× | 6,92 ms |
| Consolidamento | — | — | — | 17,04 ms → 16,02 ms | 0,843× [0,770× – 1,387×] ≈ | — | — |
| Rollback | 44,42 µs → 44,21 µs | 0,995× [0,868× – 1,264×] ≈ | 0,333× | 53,75 µs → 63,54 µs | 0,978× [0,665× – 1,352×] ≈ | 0,265× | 16,08 µs |
| Riapertura | 4,13 ms → 3,71 ms | 0,950× [0,736× – 1,317×] ≈ | 0,231× | 4,16 ms → 3,82 ms | 0,971× [0,205× – 1,248×] ≈ | 0,227× | 845,62 µs |
| COUNT iniziale | 100,67 µs → 77,33 µs | 0,803× [0,614× – 1,293×] ≈ | 0,249× | 151,42 µs → 131,17 µs | 1,058× [0,464× – 5,285×] ≈ | 0,109× | 19,25 µs |
| COUNT ripetuto | 1,62 µs → 1,42 µs | 0,894× [0,683× – 1,052×] ≈ | 2,915× | 1,46 µs → 1,50 µs | 1,000× [0,565× – 9,802×] ≈ | 2,615× | 4,21 µs |
| SUM filtrata iniziale | 48,25 µs → 57,21 µs | **1,186× [1,016× – 1,402×]** ↑ | 0,367× | 91,21 µs → 95,71 µs | 1,009× [0,604× – 1,574×] ≈ | 0,215× | 23,12 µs |
| SUM filtrata ripetuta | 1,79 µs → 1,92 µs | 1,070× [0,824× – 1,421×] ≈ | 5,921× | 2,17 µs → 2,00 µs | 0,976× [0,500× – 1,200×] ≈ | 6,975× | 12,58 µs |
| COUNT per gruppo iniziale | 91,75 µs → 93,88 µs | 1,052× [0,883× – 1,521×] ≈ | 0,575× | 126,71 µs → 126,38 µs | 0,983× [0,592× – 1,347×] ≈ | 0,503× | 62,38 µs |
| COUNT per gruppo ripetuto | 4,12 µs → 4,54 µs | 0,942× [0,699× – 2,167×] ≈ | 9,731× | 4,29 µs → 4,25 µs | 1,043× [0,830× – 1,291×] ≈ | 11,828× | 45,88 µs |
| Ricerca puntuale iniziale | 37,04 µs → 41,92 µs | 1,173× [0,903× – 1,544×] ≈ | 0,221× | 79,62 µs → 86,58 µs | 1,077× [0,599× – 1,491×] ≈ | 0,112× | 10,04 µs |
| Ricerca puntuale ripetuta | 1,29 µs → 1,67 µs | 1,143× [1,000× – 2,238×] ≈ | 3,049× | 1,83 µs → 1,46 µs | 0,717× [0,461× – 1,128×] ≈ | 3,636× | 5,00 µs |
| Finestra ordinata iniziale | 76,75 µs → 80,50 µs | 1,015× [0,888× – 1,842×] ≈ | 0,486× | 136,29 µs → 127,33 µs | 0,895× [0,199× – 1,045×] ≈ | 0,350× | 43,75 µs |
| Finestra ordinata ripetuta | 12,54 µs → 11,67 µs | 0,930× [0,702× – 1,199×] ≈ | 2,796× | 14,17 µs → 9,00 µs | **0,635× [0,517× – 0,802×]** ↓ | 3,781× | 33,88 µs |
| Equi-JOIN iniziale | 115,12 µs → 99,21 µs | **0,863× [0,731× – 0,982×]** ↓ | 0,411× | 251,25 µs → 150,79 µs | **0,596× [0,431× – 0,753×]** ↓ | 0,269× | 40,50 µs |
| Equi-JOIN ripetuta | 21,54 µs → 20,96 µs | 1,020× [0,742× – 1,388×] ≈ | 0,973× | 24,04 µs → 22,21 µs | 0,924× [0,632× – 1,071×] ≈ | 0,898× | 19,38 µs |
| Picco RSS | 7,75 MiB → 7,88 MiB | **1,016× [1,008× – 1,020×]** ↑ | 0,855× | 8,08 MiB → 8,23 MiB | 1,020× [0,996× – 1,033×] ≈ | 0,816× | 6,72 MiB |
| File principale | 224,00 KiB → 224,00 KiB | 1,000× [1,000× – 1,000×] = | 0,036× | 400,00 KiB → 400,00 KiB | 1,000× [1,000× – 1,000×] = | 0,020× | 8,00 KiB |
| Spazio allocato | 224,00 KiB → 224,00 KiB | 1,000× [1,000× – 1,000×] = | 0,036× | 400,00 KiB → 400,00 KiB | 1,000× [1,000× – 1,000×] = | 0,020× | 8,00 KiB |

### 256 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 23,05 ms → 23,04 ms | 1,000× [0,813× – 1,592×] ≈ | 0,437× | 22,79 ms → 23,99 ms | 1,048× [0,923× – 2,408×] ≈ | 0,358× | 10,06 ms |
| Caricamento SQL | 2,08 ms → 1,44 ms | **0,707× [0,606× – 0,719×]** ↓ | 0,583× | 2,03 ms → 1,53 ms | **0,725× [0,720× – 0,773×]** ↓ | 0,547× | 841,25 µs |
| Commit e checkpoint | 15,09 ms → 14,50 ms | 1,036× [0,923× – 1,850×] ≈ | 0,567× | 12,17 ms → 14,74 ms | **1,170× [1,115× – 1,907×]** ↑ | 0,472× | 8,21 ms |
| Consolidamento | — | — | — | 15,99 ms → 15,82 ms | 1,140× [0,634× – 2,097×] ≈ | — | — |
| Rollback | 45,54 µs → 42,71 µs | **0,938× [0,729× – 0,945×]** ↓ | 0,376× | 46,71 µs → 47,50 µs | **1,164× [1,017× – 1,449×]** ↑ | 0,331× | 15,71 µs |
| Riapertura | 3,97 ms → 3,97 ms | 1,040× [0,999× – 1,172×] ≈ | 0,216× | 2,68 ms → 4,35 ms | **1,343× [1,290× – 2,928×]** ↑ | 0,211× | 856,25 µs |
| COUNT iniziale | 97,00 µs → 70,88 µs | **0,695× [0,692× – 0,731×]** ↓ | 0,228× | 106,46 µs → 80,42 µs | **0,755× [0,704× – 0,950×]** ↓ | 0,201× | 16,25 µs |
| COUNT ripetuto | 1,08 µs → 1,38 µs | 1,268× [0,970× – 1,270×] ≈ | 2,879× | 1,17 µs → 1,29 µs | 1,213× [0,964× – 1,292×] ≈ | 3,128× | 3,96 µs |
| SUM filtrata iniziale | 59,00 µs → 65,54 µs | 1,111× [0,908× – 1,132×] ≈ | 0,319× | 78,04 µs → 78,71 µs | 1,009× [0,808× – 1,063×] ≈ | 0,265× | 20,88 µs |
| SUM filtrata ripetuta | 1,62 µs → 1,71 µs | 1,052× [0,683× – 1,053×] ≈ | 6,900× | 1,62 µs → 1,79 µs | 1,068× [0,975× – 1,131×] ≈ | 6,417× | 11,79 µs |
| COUNT per gruppo iniziale | 93,58 µs → 93,83 µs | 1,003× [0,872× – 1,076×] ≈ | 0,589× | 107,79 µs → 112,21 µs | **1,041× [1,041× – 1,060×]** ↑ | 0,478× | 55,25 µs |
| COUNT per gruppo ripetuto | 3,50 µs → 3,79 µs | 0,905× [0,850× – 1,300×] ≈ | 10,639× | 3,79 µs → 4,25 µs | **1,121× [1,121× – 1,150×]** ↑ | 9,490× | 39,54 µs |
| Ricerca puntuale iniziale | 35,50 µs → 35,75 µs | 1,007× [0,889× – 1,081×] ≈ | 0,853× | 246,25 µs → 249,42 µs | 0,999× [0,991× – 1,071×] ≈ | 0,138× | 34,54 µs |
| Ricerca puntuale ripetuta | 2,42 µs → 2,54 µs | 1,052× [0,906× – 1,135×] ≈ | 8,605× | 2,79 µs → 2,79 µs | 1,042× [0,776× – 1,218×] ≈ | 7,894× | 21,88 µs |
| Finestra ordinata iniziale | 163,21 µs → 166,54 µs | 1,020× [0,793× – 1,035×] ≈ | 0,989× | 463,12 µs → 472,62 µs | **1,021× [1,008× – 1,036×]** ↑ | 0,348× | 170,12 µs |
| Finestra ordinata ripetuta | 34,33 µs → 34,29 µs | 0,999× [0,829× – 1,013×] ≈ | 3,902× | 33,46 µs → 34,58 µs | **1,034× [1,007× – 1,044×]** ↑ | 4,019× | 137,58 µs |
| Equi-JOIN iniziale | 70,96 µs → 76,04 µs | 1,003× [0,806× – 1,072×] ≈ | 0,468× | 83,79 µs → 78,21 µs | 1,146× [0,933× – 1,202×] ≈ | 0,454× | 37,21 µs |
| Equi-JOIN ripetuta | 19,08 µs → 16,71 µs | **0,753× [0,703× – 0,973×]** ↓ | 1,117× | 18,79 µs → 17,71 µs | 0,942× [0,850× – 1,072×] ≈ | 0,979× | 18,79 µs |
| Picco RSS | 8,47 MiB → 8,59 MiB | **1,018× [1,007× – 1,024×]** ↑ | 0,842× | 9,56 MiB → 9,66 MiB | **1,013× [1,005× – 1,031×]** ↑ | 0,747× | 7,23 MiB |
| File principale | 288,00 KiB → 288,00 KiB | 1,000× [1,000× – 1,000×] = | 0,111× | 896,00 KiB → 896,00 KiB | 1,000× [1,000× – 1,000×] = | 0,036× | 32,00 KiB |
| Spazio allocato | 288,00 KiB → 288,00 KiB | 1,000× [1,000× – 1,000×] = | 0,111× | 896,00 KiB → 896,00 KiB | 1,000× [1,000× – 1,000×] = | 0,036× | 32,00 KiB |

### 512 righe × 3 colonne (5 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 23,33 ms → 22,76 ms | 0,967× [0,872× – 1,127×] ≈ | 0,366× | 24,16 ms → 23,71 ms | 1,029× [0,731× – 1,831×] ≈ | 0,364× | 9,22 ms |
| Caricamento SQL | 840,00 µs → 772,79 µs | **0,907× [0,813× – 0,976×]** ↓ | 0,400× | 826,12 µs → 816,38 µs | 0,984× [0,853× – 1,039×] ≈ | 0,364× | 296,00 µs |
| Commit e checkpoint | 15,27 ms → 15,18 ms | 0,951× [0,787× – 1,072×] ≈ | 0,574× | 15,15 ms → 14,24 ms | 0,933× [0,683× – 1,716×] ≈ | 0,578× | 8,23 ms |
| Consolidamento | — | — | — | 14,03 ms → 10,85 ms | 0,641× [0,620× – 1,050×] ≈ | — | — |
| Rollback | 40,46 µs → 47,38 µs | 1,182× [0,947× – 1,467×] ≈ | 0,362× | 41,71 µs → 48,58 µs | 1,002× [0,954× – 1,273×] ≈ | 0,389× | 15,71 µs |
| Riapertura | 3,93 ms → 3,98 ms | 1,012× [0,370× – 1,293×] ≈ | 0,227× | 2,88 ms → 3,86 ms | 1,629× [0,808× – 1,830×] ≈ | 0,200× | 796,92 µs |
| COUNT iniziale | 112,96 µs → 76,17 µs | **0,676× [0,550× – 0,728×]** ↓ | 0,230× | 115,21 µs → 107,38 µs | **0,648× [0,597× – 0,963×]** ↓ | 0,189× | 17,67 µs |
| COUNT ripetuto | 1,50 µs → 1,46 µs | 0,876× [0,774× – 1,093×] ≈ | 2,944× | 1,17 µs → 1,25 µs | 1,161× [0,727× – 1,260×] ≈ | 2,964× | 3,88 µs |
| SUM filtrata iniziale | 90,25 µs → 110,75 µs | **1,175× [1,093× – 1,239×]** ↑ | 0,286× | 117,75 µs → 119,25 µs | 1,013× [0,949× – 1,183×] ≈ | 0,252× | 29,54 µs |
| SUM filtrata ripetuta | 1,83 µs → 2,42 µs | **1,319× [1,001× – 2,461×]** ↑ | 8,154× | 1,88 µs → 1,83 µs | 0,954× [0,872× – 1,244×] ≈ | 9,758× | 19,46 µs |
| COUNT per gruppo iniziale | 149,75 µs → 174,71 µs | 1,143× [0,983× – 1,190×] ≈ | 0,595× | 163,38 µs → 192,42 µs | **1,123× [1,006× – 1,192×]** ↑ | 0,541× | 102,88 µs |
| COUNT per gruppo ripetuto | 3,21 µs → 4,62 µs | 1,312× [0,933× – 1,461×] ≈ | 17,955× | 3,96 µs → 4,29 µs | 1,221× [0,979× – 1,890×] ≈ | 18,989× | 81,50 µs |
| Ricerca puntuale iniziale | 45,33 µs → 55,00 µs | **1,238× [1,053× – 1,280×]** ↑ | 0,187× | 72,25 µs → 88,12 µs | **1,125× [1,014× – 1,307×]** ↑ | 0,109× | 10,08 µs |
| Ricerca puntuale ripetuta | 1,38 µs → 1,58 µs | 1,086× [0,459× – 1,280×] ≈ | 3,610× | 1,58 µs → 1,42 µs | 0,900× [0,810× – 1,267×] ≈ | 3,741× | 5,00 µs |
| Finestra ordinata iniziale | 106,25 µs → 88,75 µs | **0,760× [0,683× – 0,860×]** ↓ | 0,514× | 142,96 µs → 126,25 µs | **0,904× [0,804× – 0,927×]** ↓ | 0,339× | 47,58 µs |
| Finestra ordinata ripetuta | 13,12 µs → 12,58 µs | 1,016× [0,924× – 1,128×] ≈ | 2,687× | 11,54 µs → 12,46 µs | 0,904× [0,830× – 1,260×] ≈ | 2,846× | 33,33 µs |
| Equi-JOIN iniziale | 155,00 µs → 89,25 µs | **0,571× [0,514× – 0,579×]** ↓ | 0,492× | 274,58 µs → 81,71 µs | **0,297× [0,279× – 0,345×]** ↓ | 0,492× | 43,25 µs |
| Equi-JOIN ripetuta | 17,29 µs → 22,96 µs | **1,110× [1,021× – 1,330×]** ↑ | 0,910× | 18,21 µs → 21,08 µs | 1,064× [0,863× – 1,167×] ≈ | 1,016× | 19,12 µs |
| Picco RSS | 8,05 MiB → 8,14 MiB | **1,012× [1,006× – 1,016×]** ↑ | 0,830× | 8,27 MiB → 8,39 MiB | 1,008× [1,000× – 1,041×] ≈ | 0,806× | 6,77 MiB |
| File principale | 272,00 KiB → 272,00 KiB | 1,000× [1,000× – 1,000×] = | 0,059× | 496,00 KiB → 496,00 KiB | 1,000× [1,000× – 1,000×] = | 0,032× | 16,00 KiB |
| Spazio allocato | 272,00 KiB → 272,00 KiB | 1,000× [1,000× – 1,000×] = | 0,059× | 496,00 KiB → 496,00 KiB | 1,000× [1,000× – 1,000×] = | 0,032× | 16,00 KiB |

### 512 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 26,12 ms → 23,86 ms | **0,881× [0,641× – 0,936×]** ↓ | 0,476× | 24,03 ms → 24,51 ms | 1,013× [0,855× – 1,050×] ≈ | 0,304× | 7,46 ms |
| Caricamento SQL | 3,47 ms → 2,32 ms | **0,639× [0,603× – 0,668×]** ↓ | 0,686× | 3,36 ms → 2,18 ms | **0,649× [0,626× – 0,657×]** ↓ | 0,722× | 1,58 ms |
| Commit e checkpoint | 16,70 ms → 17,15 ms | **1,041× [1,015× – 1,149×]** ↑ | 0,496× | 15,82 ms → 15,91 ms | 1,005× [0,948× – 1,060×] ≈ | 0,625× | 8,63 ms |
| Consolidamento | — | — | — | 17,07 ms → 15,95 ms | **0,935× [0,823× – 0,953×]** ↓ | — | — |
| Rollback | 52,83 µs → 45,96 µs | **0,870× [0,755× – 0,942×]** ↓ | 0,336× | 48,04 µs → 45,75 µs | 0,952× [0,876× – 1,097×] ≈ | 0,338× | 15,46 µs |
| Riapertura | 4,28 ms → 4,79 ms | 1,017× [0,307× – 2,556×] ≈ | 0,160× | 4,50 ms → 4,25 ms | 0,709× [0,357× – 1,015×] ≈ | 0,177× | 769,12 µs |
| COUNT iniziale | 118,29 µs → 73,54 µs | **0,619× [0,555× – 0,622×]** ↓ | 0,200× | 114,29 µs → 78,38 µs | **0,623× [0,597× – 0,760×]** ↓ | 0,199× | 14,96 µs |
| COUNT ripetuto | 1,29 µs → 1,29 µs | 0,935× [0,750× – 1,240×] ≈ | 3,098× | 1,08 µs → 1,17 µs | 1,106× [1,000× – 1,120×] ≈ | 3,535× | 4,08 µs |
| SUM filtrata iniziale | 112,25 µs → 114,71 µs | 1,008× [0,892× – 1,034×] ≈ | 0,229× | 108,71 µs → 112,71 µs | 0,979× [0,956× – 1,037×] ≈ | 0,239× | 27,54 µs |
| SUM filtrata ripetuta | 1,83 µs → 1,71 µs | 0,909× [0,773× – 1,051×] ≈ | 10,709× | 1,75 µs → 2,04 µs | 1,041× [1,000× – 1,166×] ≈ | 8,819× | 18,29 µs |
| COUNT per gruppo iniziale | 159,17 µs → 153,29 µs | **0,963× [0,864× – 0,964×]** ↓ | 0,570× | 151,67 µs → 158,96 µs | 0,999× [0,906× – 1,179×] ≈ | 0,558× | 87,38 µs |
| COUNT per gruppo ripetuto | 3,17 µs → 3,21 µs | 0,855× [0,820× – 1,027×] ≈ | 21,885× | 3,33 µs → 3,38 µs | 1,012× [0,726× – 1,391×] ≈ | 20,766× | 70,21 µs |
| Ricerca puntuale iniziale | 43,83 µs → 47,71 µs | 0,989× [0,930× – 1,088×] ≈ | 0,668× | 225,62 µs → 246,67 µs | 1,008× [0,964× – 1,142×] ≈ | 0,130× | 31,88 µs |
| Ricerca puntuale ripetuta | 2,17 µs → 2,88 µs | 1,327× [0,875× – 2,077×] ≈ | 7,043× | 2,50 µs → 2,62 µs | 1,050× [0,938× – 1,259×] ≈ | 7,969× | 20,42 µs |
| Finestra ordinata iniziale | 231,67 µs → 178,46 µs | **0,721× [0,638× – 0,846×]** ↓ | 0,869× | 477,08 µs → 457,50 µs | 0,955× [0,835× – 1,028×] ≈ | 0,345× | 157,79 µs |
| Finestra ordinata ripetuta | 32,79 µs → 33,29 µs | 1,010× [0,871× – 1,060×] ≈ | 3,928× | 32,92 µs → 32,12 µs | 0,976× [0,865× – 1,140×] ≈ | 4,103× | 131,12 µs |
| Equi-JOIN iniziale | 70,46 µs → 73,00 µs | 1,039× [0,798× – 1,059×] ≈ | 0,509× | 70,88 µs → 72,12 µs | 0,972× [0,960× – 1,226×] ≈ | 0,513× | 37,25 µs |
| Equi-JOIN ripetuta | 18,88 µs → 17,25 µs | **0,794× [0,676× – 0,914×]** ↓ | 1,075× | 17,58 µs → 16,83 µs | 0,929× [0,854× – 1,026×] ≈ | 1,035× | 17,42 µs |
| Picco RSS | 8,78 MiB → 9,02 MiB | **1,023× [1,012× – 1,030×]** ↑ | 0,808× | 9,78 MiB → 10,06 MiB | 1,029× [0,998× – 1,042×] ≈ | 0,724× | 7,28 MiB |
| File principale | 400,00 KiB → 400,00 KiB | 1,000× [1,000× – 1,000×] = | 0,140× | 1,03 MiB → 1,03 MiB | 1,000× [1,000× – 1,000×] = | 0,053× | 56,00 KiB |
| Spazio allocato | 400,00 KiB → 400,00 KiB | 1,000× [1,000× – 1,000×] = | 0,140× | 1,03 MiB → 1,03 MiB | 1,000× [1,000× – 1,000×] = | 0,053× | 56,00 KiB |

### 1.000 righe × 3 colonne (5 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 24,89 ms → 26,70 ms | 1,073× [0,930× – 1,202×] ≈ | 0,373× | 25,83 ms → 24,60 ms | 0,933× [0,916× – 1,019×] ≈ | 0,390× | 10,05 ms |
| Caricamento SQL | 1,06 ms → 882,12 µs | **0,842× [0,730× – 0,894×]** ↓ | 0,631× | 1,24 ms → 969,33 µs | **0,769× [0,640× – 0,863×]** ↓ | 0,591× | 584,83 µs |
| Commit e checkpoint | 16,03 ms → 16,39 ms | 1,022× [0,999× – 1,152×] ≈ | 0,494× | 16,95 ms → 18,09 ms | 0,978× [0,794× – 1,140×] ≈ | 0,469× | 8,48 ms |
| Consolidamento | — | — | — | 18,02 ms → 16,88 ms | 1,045× [0,892× – 1,245×] ≈ | — | — |
| Rollback | 44,12 µs → 46,62 µs | 1,116× [0,904× – 1,238×] ≈ | 0,379× | 52,75 µs → 51,21 µs | 0,987× [0,877× – 1,080×] ≈ | 0,366× | 18,92 µs |
| Riapertura | 4,56 ms → 4,84 ms | 1,051× [0,649× – 1,285×] ≈ | 0,177× | 3,97 ms → 3,72 ms | 1,015× [0,623× – 1,147×] ≈ | 0,230× | 860,42 µs |
| COUNT iniziale | 140,71 µs → 72,42 µs | **0,549× [0,508× – 0,613×]** ↓ | 0,222× | 195,29 µs → 114,50 µs | **0,601× [0,529× – 0,657×]** ↓ | 0,149× | 16,12 µs |
| COUNT ripetuto | 1,62 µs → 1,33 µs | 0,821× [0,427× – 1,320×] ≈ | 3,155× | 1,50 µs → 1,29 µs | 0,886× [0,609× – 1,059×] ≈ | 3,155× | 4,21 µs |
| SUM filtrata iniziale | 147,58 µs → 144,04 µs | 1,086× [0,970× – 1,139×] ≈ | 0,362× | 203,58 µs → 198,21 µs | 0,967× [0,934× – 1,075×] ≈ | 0,244× | 51,38 µs |
| SUM filtrata ripetuta | 1,96 µs → 2,42 µs | 1,261× [0,889× – 2,520×] ≈ | 16,463× | 2,08 µs → 2,00 µs | 1,080× [0,762× – 1,143×] ≈ | 20,143× | 40,25 µs |
| COUNT per gruppo iniziale | 252,50 µs → 250,62 µs | 0,991× [0,981× – 1,208×] ≈ | 0,727× | 299,21 µs → 304,54 µs | 1,015× [0,826× – 1,134×] ≈ | 0,594× | 181,04 µs |
| COUNT per gruppo ripetuto | 3,50 µs → 4,83 µs | 1,329× [0,558× – 1,566×] ≈ | 32,012× | 3,83 µs → 5,08 µs | 1,298× [0,826× – 1,877×] ≈ | 29,373× | 151,12 µs |
| Ricerca puntuale iniziale | 59,38 µs → 60,25 µs | 0,995× [0,957× – 1,317×] ≈ | 0,159× | 96,25 µs → 98,29 µs | 1,038× [0,917× – 1,085×] ≈ | 0,104× | 9,54 µs |
| Ricerca puntuale ripetuta | 1,42 µs → 1,54 µs | 1,088× [0,971× – 1,310×] ≈ | 3,499× | 1,50 µs → 1,50 µs | 1,000× [0,875× – 1,228×] ≈ | 3,630× | 5,29 µs |
| Finestra ordinata iniziale | 164,71 µs → 77,33 µs | **0,503× [0,456× – 0,569×]** ↓ | 0,605× | 236,79 µs → 125,00 µs | **0,546× [0,460× – 0,613×]** ↓ | 0,383× | 46,79 µs |
| Finestra ordinata ripetuta | 10,83 µs → 10,83 µs | 0,964× [0,810× – 1,627×] ≈ | 3,191× | 12,17 µs → 10,92 µs | 1,000× [0,690× – 1,343×] ≈ | 2,698× | 32,04 µs |
| Equi-JOIN iniziale | 212,04 µs → 80,46 µs | **0,391× [0,360× – 0,432×]** ↓ | 0,497× | 421,71 µs → 96,88 µs | **0,219× [0,208× – 0,235×]** ↓ | 0,450× | 43,58 µs |
| Equi-JOIN ripetuta | 18,62 µs → 19,83 µs | 1,076× [0,849× – 1,268×] ≈ | 1,064× | 21,88 µs → 22,00 µs | 0,998× [0,826× – 1,101×] ≈ | 1,000× | 20,75 µs |
| Picco RSS | 8,19 MiB → 8,30 MiB | 1,015× [1,000× – 1,019×] ≈ | 0,818× | 8,64 MiB → 9,14 MiB | **1,013× [1,010× – 1,065×]** ↑ | 0,744× | 6,80 MiB |
| File principale | 352,00 KiB → 352,00 KiB | 1,000× [1,000× – 1,000×] = | 0,057× | 656,00 KiB → 656,00 KiB | 1,000× [1,000× – 1,000×] = | 0,030× | 20,00 KiB |
| Spazio allocato | 352,00 KiB → 352,00 KiB | 1,000× [1,000× – 1,000×] = | 0,057× | 656,00 KiB → 656,00 KiB | 1,000× [1,000× – 1,000×] = | 0,030× | 20,00 KiB |

### 1.000 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 24,18 ms → 24,77 ms | **1,029× [1,025× – 1,057×]** ↑ | 0,408× | 25,90 ms → 25,33 ms | 0,937× [0,887× – 1,162×] ≈ | 0,375× | 10,08 ms |
| Caricamento SQL | 5,99 ms → 3,63 ms | **0,606× [0,490× – 0,624×]** ↓ | 0,851× | 5,89 ms → 3,65 ms | **0,622× [0,593× – 0,625×]** ↓ | 0,835× | 3,05 ms |
| Commit e checkpoint | 17,21 ms → 15,61 ms | **0,949× [0,874× – 0,962×]** ↓ | 0,552× | 16,27 ms → 17,49 ms | 1,075× [0,847× – 1,081×] ≈ | 0,514× | 8,01 ms |
| Consolidamento | — | — | — | 19,94 ms → 19,90 ms | 1,047× [0,944× – 1,053×] ≈ | — | — |
| Rollback | 49,08 µs → 45,12 µs | 0,922× [0,838× – 1,050×] ≈ | 0,374× | 44,12 µs → 43,88 µs | 1,002× [0,960× – 1,095×] ≈ | 0,352× | 15,38 µs |
| Riapertura | 4,16 ms → 4,53 ms | **1,091× [1,053× – 1,325×]** ↑ | 0,164× | 3,06 ms → 4,19 ms | **1,369× [1,005× – 1,386×]** ↑ | 0,179× | 741,67 µs |
| COUNT iniziale | 139,08 µs → 69,33 µs | **0,499× [0,492× – 0,500×]** ↓ | 0,251× | 127,08 µs → 68,00 µs | **0,542× [0,473× – 0,552×]** ↓ | 0,256× | 17,42 µs |
| COUNT ripetuto | 1,21 µs → 1,33 µs | 1,103× [0,897× – 1,279×] ≈ | 3,157× | 1,08 µs → 1,29 µs | **1,193× [1,192× – 1,292×]** ↑ | 3,257× | 4,21 µs |
| SUM filtrata iniziale | 186,42 µs → 180,12 µs | 0,964× [0,827× – 1,013×] ≈ | 0,263× | 158,67 µs → 149,46 µs | **0,942× [0,904× – 0,951×]** ↓ | 0,311× | 47,42 µs |
| SUM filtrata ripetuta | 1,75 µs → 1,75 µs | 1,024× [0,812× – 1,105×] ≈ | 21,047× | 1,79 µs → 1,58 µs | **0,950× [0,884× – 0,977×]** ↓ | 23,557× | 37,29 µs |
| COUNT per gruppo iniziale | 274,50 µs → 262,71 µs | **0,957× [0,870× – 0,962×]** ↓ | 0,631× | 236,04 µs → 237,83 µs | 1,016× [0,954× – 1,026×] ≈ | 0,690× | 161,54 µs |
| COUNT per gruppo ripetuto | 3,75 µs → 3,25 µs | 0,985× [0,867× – 1,287×] ≈ | 40,192× | 3,58 µs → 2,88 µs | 0,958× [0,462× – 1,023×] ≈ | 45,435× | 130,62 µs |
| Ricerca puntuale iniziale | 55,25 µs → 54,96 µs | 0,995× [0,896× – 1,088×] ≈ | 0,606× | 237,75 µs → 238,79 µs | **1,011× [1,003× – 1,019×]** ↑ | 0,147× | 35,08 µs |
| Ricerca puntuale ripetuta | 2,12 µs → 2,54 µs | **1,090× [1,020× – 1,216×]** ↑ | 9,352× | 2,12 µs → 2,58 µs | **1,240× [1,135× – 1,745×]** ↑ | 8,436× | 21,79 µs |
| Finestra ordinata iniziale | 288,29 µs → 173,92 µs | **0,607× [0,493× – 0,612×]** ↓ | 1,008× | 569,46 µs → 465,08 µs | **0,823× [0,784× – 0,876×]** ↓ | 0,370× | 171,92 µs |
| Finestra ordinata ripetuta | 35,29 µs → 33,54 µs | **0,980× [0,809× – 0,989×]** ↓ | 4,099× | 31,92 µs → 33,46 µs | 1,054× [0,980× – 1,171×] ≈ | 4,097× | 137,08 µs |
| Equi-JOIN iniziale | 71,25 µs → 72,12 µs | 1,003× [0,913× – 1,065×] ≈ | 0,534× | 66,29 µs → 72,62 µs | 1,096× [0,912× – 1,197×] ≈ | 0,516× | 39,79 µs |
| Equi-JOIN ripetuta | 17,58 µs → 14,17 µs | **0,837× [0,780× – 0,959×]** ↓ | 1,156× | 18,62 µs → 14,58 µs | **0,780× [0,754× – 0,931×]** ↓ | 1,123× | 16,83 µs |
| Picco RSS | 9,33 MiB → 9,61 MiB | **1,030× [1,025× – 1,044×]** ↑ | 0,769× | 10,56 MiB → 10,73 MiB | **1,016× [1,012× – 1,021×]** ↑ | 0,692× | 7,42 MiB |
| File principale | 592,00 KiB → 592,00 KiB | 1,000× [1,000× – 1,000×] = | 0,169× | 1,30 MiB → 1,30 MiB | 1,000× [1,000× – 1,000×] = | 0,075× | 100,00 KiB |
| Spazio allocato | 592,00 KiB → 592,00 KiB | 1,000× [1,000× – 1,000×] = | 0,169× | 1,30 MiB → 1,30 MiB | 1,000× [1,000× – 1,000×] = | 0,075× | 100,00 KiB |

### 10.000 righe × 3 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 23,91 ms → 25,67 ms | **1,093× [1,030× – 1,161×]** ↑ | 0,361× | 25,12 ms → 23,19 ms | 0,979× [0,545× – 1,085×] ≈ | 0,359× | 9,27 ms |
| Caricamento SQL | 5,22 ms → 2,98 ms | **0,572× [0,533× – 0,576×]** ↓ | 1,568× | 5,26 ms → 2,94 ms | **0,565× [0,549× – 0,592×]** ↓ | 1,601× | 4,68 ms |
| Commit e checkpoint | 21,08 ms → 22,28 ms | **1,057× [1,054× – 1,079×]** ↑ | 0,283× | 20,94 ms → 20,39 ms | 0,974× [0,598× – 1,005×] ≈ | 0,309× | 6,30 ms |
| Consolidamento | — | — | — | 26,01 ms → 25,64 ms | **0,967× [0,962× – 0,990×]** ↓ | — | — |
| Rollback | 40,92 µs → 37,38 µs | **0,907× [0,894× – 0,913×]** ↓ | 0,823× | 38,88 µs → 38,04 µs | 0,958× [0,924× – 1,042×] ≈ | 0,788× | 29,96 µs |
| Riapertura | 4,81 ms → 3,74 ms | **0,754× [0,749× – 0,956×]** ↓ | 0,182× | 4,19 ms → 4,46 ms | **1,212× [1,025× – 1,980×]** ↑ | 0,151× | 681,04 µs |
| COUNT iniziale | 510,88 µs → 66,25 µs | **0,130× [0,115× – 0,134×]** ↓ | 0,236× | 497,75 µs → 65,25 µs | **0,131× [0,127× – 0,142×]** ↓ | 0,237× | 15,67 µs |
| COUNT ripetuto | 1,46 µs → 1,25 µs | **0,857× [0,829× – 0,969×]** ↓ | 3,518× | 1,08 µs → 2,83 µs | **2,300× [1,200× – 2,616×]** ↑ | 1,536× | 4,38 µs |
| SUM filtrata iniziale | 1,01 ms → 917,67 µs | **0,904× [0,895× – 0,925×]** ↓ | 0,339× | 1,18 ms → 1,05 ms | **0,927× [0,871× – 0,927×]** ↓ | 0,296× | 309,62 µs |
| SUM filtrata ripetuta | 1,62 µs → 1,75 µs | 1,077× [0,975× – 1,263×] ≈ | 170,8× | 1,54 µs → 1,67 µs | 1,027× [0,953× – 1,111×] ≈ | 179,4× | 299,00 µs |
| COUNT per gruppo iniziale | 1,79 ms → 1,72 ms | **0,957× [0,949× – 0,989×]** ↓ | 0,777× | 1,93 ms → 1,83 ms | **0,949× [0,946× – 0,977×]** ↓ | 0,737× | 1,35 ms |
| COUNT per gruppo ripetuto | 3,17 µs → 5,12 µs | 1,598× [0,948× – 1,901×] ≈ | 244,8× | 3,17 µs → 3,54 µs | **1,118× [1,079× – 1,488×]** ↑ | 353,6× | 1,25 ms |
| Ricerca puntuale iniziale | 50,00 µs → 54,33 µs | 1,062× [0,977× – 1,087×] ≈ | 0,163× | 78,92 µs → 76,25 µs | 0,981× [0,966× – 1,074×] ≈ | 0,122× | 8,88 µs |
| Ricerca puntuale ripetuta | 1,25 µs → 1,17 µs | 0,934× [0,849× – 1,000×] ≈ | 3,642× | 1,17 µs → 1,33 µs | **1,143× [1,100× – 1,193×]** ↑ | 3,219× | 4,25 µs |
| Finestra ordinata iniziale | 933,00 µs → 75,50 µs | **0,079× [0,071× – 0,082×]** ↓ | 0,530× | 1,23 ms → 100,96 µs | **0,082× [0,076× – 0,086×]** ↓ | 0,394× | 37,46 µs |
| Finestra ordinata ripetuta | 10,12 µs → 8,71 µs | 0,835× [0,741× – 1,080×] ≈ | 3,287× | 9,17 µs → 8,71 µs | 0,918× [0,855× – 1,035×] ≈ | 3,401× | 29,92 µs |
| Equi-JOIN iniziale | 278,58 µs → 70,33 µs | **0,252× [0,202× – 0,275×]** ↓ | 0,485× | 310,17 µs → 68,62 µs | **0,220× [0,202× – 0,227×]** ↓ | 0,542× | 37,12 µs |
| Equi-JOIN ripetuta | 17,54 µs → 15,88 µs | 0,905× [0,805× – 1,050×] ≈ | 1,031× | 17,12 µs → 17,71 µs | 1,034× [0,749× – 1,118×] ≈ | 0,925× | 16,46 µs |
| Picco RSS | 9,94 MiB → 10,05 MiB | **1,011× [1,008× – 1,013×]** ↑ | 0,717× | 11,95 MiB → 11,97 MiB | **1,001× [1,001× – 1,009×]** ↑ | 0,602× | 7,20 MiB |
| File principale | 1,41 MiB → 1,41 MiB | 1,000× [1,000× – 1,000×] = | 0,086× | 3,09 MiB → 3,09 MiB | 1,000× [1,000× – 1,000×] = | 0,039× | 124,00 KiB |
| Spazio allocato | 1,41 MiB → 1,41 MiB | 1,000× [1,000× – 1,000×] = | 0,086× | 3,09 MiB → 3,09 MiB | 1,000× [1,000× – 1,000×] = | 0,039× | 124,00 KiB |

### 10.000 righe × 30 colonne (3 coppie)

| Misura | Delta prima → dopo | Delta C/P [min–max] | Delta R/C | Consolidato prima → dopo | Consolidato C/P [min–max] | Consolidato R/C | Riferimento |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Apertura iniziale | 24,81 ms → 18,79 ms | **0,832× [0,411× – 0,996×]** ↓ | 0,544× | 20,92 ms → 16,17 ms | 0,681× [0,675× – 1,310×] ≈ | 0,504× | 7,11 ms |
| Caricamento SQL | 53,75 ms → 36,34 ms | **0,676× [0,566× – 0,702×]** ↓ | 0,813× | 53,95 ms → 30,52 ms | **0,556× [0,512× – 0,603×]** ↓ | 0,968× | 29,54 ms |
| Commit e checkpoint | 24,58 ms → 29,01 ms | 1,069× [0,836× – 1,425×] ≈ | 0,538× | 23,73 ms → 23,12 ms | 0,892× [0,877× – 1,046×] ≈ | 0,502× | 11,62 ms |
| Consolidamento | — | — | — | 42,72 ms → 33,00 ms | **0,829× [0,587× – 0,913×]** ↓ | — | — |
| Rollback | 51,12 µs → 44,96 µs | **0,907× [0,879× – 0,944×]** ↓ | 0,375× | 49,71 µs → 47,71 µs | **0,958× [0,894× – 0,960×]** ↓ | 0,381× | 16,88 µs |
| Riapertura | 4,56 ms → 4,04 ms | **0,410× [0,265× – 0,886×]** ↓ | 0,195× | 4,23 ms → 1,97 ms | **0,621× [0,379× – 0,636×]** ↓ | 0,422× | 778,83 µs |
| COUNT iniziale | 527,50 µs → 88,83 µs | **0,168× [0,168× – 0,172×]** ↓ | 0,313× | 535,50 µs → 94,42 µs | **0,185× [0,164× – 0,188×]** ↓ | 0,298× | 27,83 µs |
| COUNT ripetuto | 1,08 µs → 1,29 µs | 0,923× [0,912× – 1,333×] ≈ | 9,690× | 1,12 µs → 1,29 µs | **1,111× [1,107× – 1,193×]** ↑ | 9,481× | 12,25 µs |
| SUM filtrata iniziale | 1,60 ms → 1,50 ms | 0,943× [0,929× – 1,033×] ≈ | 0,221× | 1,17 ms → 1,06 ms | **0,915× [0,908× – 0,925×]** ↓ | 0,317× | 332,04 µs |
| SUM filtrata ripetuta | 1,58 µs → 1,67 µs | 1,027× [0,932× – 1,052×] ≈ | 189,8× | 1,58 µs → 1,62 µs | 1,027× [0,929× – 1,053×] ≈ | 197,2× | 318,75 µs |
| COUNT per gruppo iniziale | 2,34 ms → 2,25 ms | **0,955× [0,940× – 0,969×]** ↓ | 0,597× | 1,94 ms → 1,82 ms | **0,953× [0,941× – 0,956×]** ↓ | 0,741× | 1,33 ms |
| COUNT per gruppo ripetuto | 2,71 µs → 3,42 µs | **1,262× [1,095× – 2,180×]** ↑ | 378,8× | 2,79 µs → 3,21 µs | **1,149× [1,015× – 1,369×]** ↑ | 406,0× | 1,29 ms |
| Ricerca puntuale iniziale | 55,83 µs → 55,17 µs | 1,000× [0,946× – 1,004×] ≈ | 0,597× | 233,88 µs → 232,00 µs | 0,932× [0,917× – 1,007×] ≈ | 0,150× | 32,92 µs |
| Ricerca puntuale ripetuta | 2,21 µs → 2,58 µs | 1,170× [0,964× – 2,443×] ≈ | 7,937× | 2,21 µs → 2,50 µs | **1,130× [1,038× – 1,200×]** ↑ | 8,884× | 21,71 µs |
| Finestra ordinata iniziale | 1,56 ms → 171,04 µs | **0,110× [0,106× – 0,113×]** ↓ | 0,967× | 2,83 ms → 406,38 µs | **0,141× [0,138× – 0,144×]** ↓ | 0,425× | 164,04 µs |
| Finestra ordinata ripetuta | 32,58 µs → 33,33 µs | 0,966× [0,902× – 1,067×] ≈ | 4,153× | 33,83 µs → 32,38 µs | **0,958× [0,957× – 0,988×]** ↓ | 4,224× | 137,00 µs |
| Equi-JOIN iniziale | 68,21 µs → 71,42 µs | 1,023× [0,990× – 1,069×] ≈ | 0,548× | 65,79 µs → 68,62 µs | **1,043× [1,040× – 1,057×]** ↑ | 0,568× | 36,17 µs |
| Equi-JOIN ripetuta | 15,75 µs → 14,12 µs | **0,911× [0,848× – 0,995×]** ↓ | 1,194× | 16,00 µs → 14,17 µs | **0,887× [0,861× – 0,893×]** ↓ | 1,191× | 16,88 µs |
| Picco RSS | 17,53 MiB → 17,75 MiB | **1,005× [1,003× – 1,019×]** ↑ | 0,486× | 18,58 MiB → 18,78 MiB | **1,011× [1,002× – 1,015×]** ↑ | 0,461× | 8,62 MiB |
| File principale | 3,78 MiB → 3,78 MiB | 1,000× [1,000× – 1,000×] = | 0,237× | 8,00 MiB → 8,00 MiB | 1,000× [1,000× – 1,000×] = | 0,112× | 916,00 KiB |
| Spazio allocato | 3,78 MiB → 3,78 MiB | 1,000× [1,000× – 1,000×] = | 0,237× | 8,00 MiB → 8,00 MiB | 1,000× [1,000× – 1,000×] = | 0,112× | 916,00 KiB |

## Finestra isolata alla soglia del 25%

La finestra seleziona esattamente un quarto delle righe, dopo il commit e l'eventuale consolidamento. È la prima interrogazione sul proprietario vivo. Le misure includono la materializzazione dei valori. Gli oracoli verificano ogni cella e l'ordine, le impronte del file principale e il WAL ritirato. Il picco RSS riguarda l'intero processo.

- 256 righe, chiavi da 97 a 160, 64 risultati.
- 512 righe, chiavi da 193 a 320, 128 risultati. L'intervallo attraversa il confine del tile di 256 righe.

### 256 righe × 3 colonne · 64 selezionate · Delta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 208,08 µs | 210,62 µs | 1,048× [0,895× – 1,074×] ≈ | 5 |
| Commit | 14,69 ms | 15,35 ms | 1,071× [0,945× – 1,134×] ≈ | 5 |
| RSS | 7,30 MiB | 7,30 MiB | 1,004× [0,977× – 1,006×] ≈ | 5 |
| Picco RSS | 7,30 MiB | 7,30 MiB | 1,004× [0,977× – 1,006×] ≈ | 5 |
| File principale | 224,00 KiB | 224,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |

### 256 righe × 3 colonne · 64 selezionate · Consolidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 284,58 µs | 315,62 µs | 1,040× [0,882× – 1,109×] ≈ | 5 |
| Commit | 15,80 ms | 16,00 ms | 1,001× [0,883× – 1,219×] ≈ | 5 |
| RSS | 7,75 MiB | 7,77 MiB | 0,998× [0,984× – 1,010×] ≈ | 5 |
| Picco RSS | 7,75 MiB | 7,77 MiB | 0,998× [0,984× – 1,010×] ≈ | 5 |
| File principale | 400,00 KiB | 400,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |
| Consolidamento | 17,01 ms | 16,03 ms | 1,004× [0,736× – 1,057×] ≈ | 5 |

### 256 righe × 30 colonne · 64 selezionate · Delta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 217,88 µs | 179,96 µs | **0,915× [0,826× – 0,944×]** ↓ | 5 |
| Commit | 14,50 ms | 15,64 ms | 1,022× [0,960× – 1,120×] ≈ | 5 |
| RSS | 7,89 MiB | 7,95 MiB | 1,010× [0,996× – 1,018×] ≈ | 5 |
| Picco RSS | 7,89 MiB | 7,95 MiB | 1,010× [0,996× – 1,018×] ≈ | 5 |
| File principale | 288,00 KiB | 288,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |

### 256 righe × 30 colonne · 64 selezionate · Consolidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 601,67 µs | 574,96 µs | 1,021× [0,774× – 1,044×] ≈ | 5 |
| Commit | 14,36 ms | 15,51 ms | 1,089× [0,727× – 1,217×] ≈ | 5 |
| RSS | 9,02 MiB | 9,11 MiB | **1,009× [1,003× – 1,019×]** ↑ | 5 |
| Picco RSS | 9,02 MiB | 9,11 MiB | **1,009× [1,003× – 1,019×]** ↑ | 5 |
| File principale | 896,00 KiB | 896,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |
| Consolidamento | 19,01 ms | 18,01 ms | 0,949× [0,744× – 1,064×] ≈ | 5 |

### 512 righe × 3 colonne · 128 selezionate · Delta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 224,79 µs | 175,29 µs | **0,778× [0,713× – 0,814×]** ↓ | 5 |
| Commit | 15,19 ms | 17,00 ms | **1,082× [1,008× – 1,403×]** ↑ | 5 |
| RSS | 7,56 MiB | 7,53 MiB | 0,996× [0,992× – 1,006×] ≈ | 5 |
| Picco RSS | 7,56 MiB | 7,53 MiB | 0,996× [0,992× – 1,006×] ≈ | 5 |
| File principale | 272,00 KiB | 272,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |

### 512 righe × 3 colonne · 128 selezionate · Consolidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 344,21 µs | 298,04 µs | **0,784× [0,725× – 0,889×]** ↓ | 5 |
| Commit | 16,03 ms | 14,97 ms | 1,031× [0,651× – 1,074×] ≈ | 5 |
| RSS | 8,02 MiB | 8,02 MiB | 1,000× [0,996× – 1,046×] ≈ | 5 |
| Picco RSS | 8,02 MiB | 8,02 MiB | 1,000× [0,996× – 1,046×] ≈ | 5 |
| File principale | 496,00 KiB | 496,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |
| Consolidamento | 18,02 ms | 17,04 ms | 0,946× [0,787× – 1,077×] ≈ | 5 |

### 512 righe × 30 colonne · 128 selezionate · Delta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 294,71 µs | 253,62 µs | **0,828× [0,697× – 0,937×]** ↓ | 5 |
| Commit | 16,21 ms | 15,97 ms | 0,979× [0,919× – 1,164×] ≈ | 5 |
| RSS | 8,25 MiB | 8,42 MiB | **1,013× [1,004× – 1,025×]** ↑ | 5 |
| Picco RSS | 8,25 MiB | 8,42 MiB | **1,013× [1,004× – 1,025×]** ↑ | 5 |
| File principale | 400,00 KiB | 400,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |

### 512 righe × 30 colonne · 128 selezionate · Consolidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra ordinata | 641,58 µs | 579,88 µs | 0,916× [0,803× – 1,032×] ≈ | 5 |
| Commit | 18,06 ms | 15,96 ms | 1,042× [0,756× – 1,373×] ≈ | 5 |
| RSS | 9,36 MiB | 9,45 MiB | **1,010× [1,010× – 1,022×]** ↑ | 5 |
| Picco RSS | 9,36 MiB | 9,45 MiB | **1,010× [1,010× – 1,022×]** ↑ | 5 |
| File principale | 1,03 MiB | 1,03 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| Consolidamento | 19,07 ms | 18,00 ms | 0,896× [0,822× – 1,281×] ≈ | 5 |

## Confini del controllo finestra e COUNT

100.000 righe × 30 colonne, 5 coppie per layout. Aperture e interrogazioni sono temporizzate separatamente. La memoria di picco segue l'intero processo.

La seconda finestra sul proprietario riaperto seleziona le chiavi da 25001 a 25128, distinte da quelle della prima. Il COUNT vivo segue la prima finestra. Il COUNT dopo una ulteriore riapertura è la prima interrogazione del nuovo proprietario. La cache fisica del sistema operativo rimane attiva.

## Controllo finestra e COUNT

### Delta · Versione · Prima → Candidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra sul proprietario vivo | 1,93 ms | 321,75 µs | **0,167× [0,155× – 0,256×]** ↓ | 5 |
| Prima finestra dopo riapertura | 16,66 ms | 15,16 ms | **0,917× [0,902× – 0,920×]** ↓ | 5 |
| Apertura per finestre | 4,92 ms | 4,28 ms | **0,870× [0,275× – 0,985×]** ↓ | 5 |
| Commit | 132,88 ms | 130,67 ms | 0,954× [0,815× – 1,018×] ≈ | 5 |
| RSS dopo finestra viva | 12,78 MiB | 12,83 MiB | **1,004× [1,001× – 1,010×]** ↑ | 5 |
| Picco RSS dopo finestra viva | 12,78 MiB | 12,83 MiB | **1,004× [1,001× – 1,010×]** ↑ | 5 |
| RSS dopo prima finestra riaperta | 12,91 MiB | 12,92 MiB | 1,001× [0,998× – 1,007×] ≈ | 5 |
| Picco RSS dopo prima finestra riaperta | 12,91 MiB | 12,92 MiB | 1,001× [0,998× – 1,007×] ≈ | 5 |
| File principale | 35,67 MiB | 35,67 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| Seconda finestra disgiunta dopo riapertura | 16,56 ms | 190,38 µs | **0,012× [0,011× – 0,012×]** ↓ | 5 |
| RSS dopo seconda finestra riaperta | 13,00 MiB | 13,03 MiB | 1,004× [0,998× – 1,008×] ≈ | 5 |
| Picco RSS dopo seconda finestra riaperta | 13,00 MiB | 13,03 MiB | 1,004× [0,998× – 1,008×] ≈ | 5 |
| Primo COUNT dopo finestra sul proprietario vivo | 4,69 ms | 42,67 µs | **0,009× [0,008× – 0,014×]** ↓ | 5 |
| RSS dopo COUNT vivo | 12,83 MiB | 12,84 MiB | 1,001× [0,999× – 1,007×] ≈ | 5 |
| Picco RSS dopo COUNT vivo | 12,83 MiB | 12,84 MiB | 1,001× [0,999× – 1,007×] ≈ | 5 |
| Apertura per COUNT | 214,33 µs | 1,52 ms | 0,998× [0,050× – 22,546×] ≈ | 5 |
| COUNT come prima lettura del nuovo proprietario | 4,58 ms | 4,06 ms | **0,893× [0,840× – 0,951×]** ↓ | 5 |
| RSS dopo COUNT riaperto | 13,06 MiB | 13,12 MiB | **1,005× [1,001× – 1,012×]** ↑ | 5 |
| Picco RSS dopo COUNT riaperto | 13,06 MiB | 13,12 MiB | **1,005× [1,001× – 1,012×]** ↑ | 5 |

### Delta · Proprietario · Prima / vivo → Prima / riaperto

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra | 1,93 ms | 16,66 ms | **8,609× [7,873× – 8,687×]** ↑ | 5 |

### Delta · Intervallo · Prima / prima lettura riaperta → Prima / seconda finestra riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Finestra ordinata | 16,66 ms | 16,56 ms | **0,991× [0,990× – 0,995×]** ↓ | 5 |

### Delta · Proprietario · Prima / vivo dopo finestra → Prima / prima lettura riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| COUNT | 4,69 ms | 4,58 ms | 0,977× [0,971× – 1,053×] ≈ | 5 |

### Delta · Proprietario · Candidato / vivo → Candidato / riaperto

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra | 321,75 µs | 15,16 ms | **46,858× [28,161× – 50,589×]** ↑ | 5 |

### Delta · Intervallo · Candidato / prima lettura riaperta → Candidato / seconda finestra riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Finestra ordinata | 15,16 ms | 190,38 µs | **0,013× [0,012× – 0,013×]** ↓ | 5 |

### Delta · Proprietario · Candidato / vivo dopo finestra → Candidato / prima lettura riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| COUNT | 42,67 µs | 4,06 ms | **95,936× [64,026× – 104,8×]** ↑ | 5 |

### Consolidato · Versione · Prima → Candidato

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra sul proprietario vivo | 2,27 ms | 611,12 µs | **0,271× [0,264× – 0,276×]** ↓ | 5 |
| Prima finestra dopo riapertura | 27,20 ms | 26,58 ms | **0,970× [0,968× – 0,988×]** ↓ | 5 |
| Apertura per finestre | 5,31 ms | 4,19 ms | 0,841× [0,392× – 1,835×] ≈ | 5 |
| Commit | 131,17 ms | 131,42 ms | 1,002× [0,817× – 1,027×] ≈ | 5 |
| RSS dopo finestra viva | 13,67 MiB | 13,70 MiB | 1,002× [1,000× – 1,007×] ≈ | 5 |
| Picco RSS dopo finestra viva | 13,67 MiB | 13,70 MiB | 1,002× [1,000× – 1,007×] ≈ | 5 |
| RSS dopo prima finestra riaperta | 13,86 MiB | 13,88 MiB | 0,995× [0,971× – 1,008×] ≈ | 5 |
| Picco RSS dopo prima finestra riaperta | 13,86 MiB | 13,88 MiB | 0,995× [0,971× – 1,008×] ≈ | 5 |
| File principale | 74,72 MiB | 74,72 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| Seconda finestra disgiunta dopo riapertura | 26,95 ms | 621,96 µs | **0,023× [0,023× – 0,024×]** ↓ | 5 |
| RSS dopo seconda finestra riaperta | 13,97 MiB | 13,98 MiB | 0,994× [0,970× – 1,007×] ≈ | 5 |
| Picco RSS dopo seconda finestra riaperta | 13,97 MiB | 13,98 MiB | 0,994× [0,970× – 1,007×] ≈ | 5 |
| Primo COUNT dopo finestra sul proprietario vivo | 4,65 ms | 49,25 µs | **0,011× [0,010× – 0,013×]** ↓ | 5 |
| RSS dopo COUNT vivo | 13,69 MiB | 13,72 MiB | **1,002× [1,001× – 1,007×]** ↑ | 5 |
| Picco RSS dopo COUNT vivo | 13,69 MiB | 13,72 MiB | **1,002× [1,001× – 1,007×]** ↑ | 5 |
| Apertura per COUNT | 4,58 ms | 4,93 ms | 1,120× [0,288× – 3,254×] ≈ | 5 |
| COUNT come prima lettura del nuovo proprietario | 4,59 ms | 4,08 ms | **0,892× [0,868× – 0,912×]** ↓ | 5 |
| RSS dopo COUNT riaperto | 14,03 MiB | 14,09 MiB | 0,996× [0,973× – 1,010×] ≈ | 5 |
| Picco RSS dopo COUNT riaperto | 14,03 MiB | 14,09 MiB | 0,996× [0,973× – 1,010×] ≈ | 5 |
| Consolidamento | 339,43 ms | 231,66 ms | **0,686× [0,656× – 0,726×]** ↓ | 5 |

### Consolidato · Proprietario · Prima / vivo → Prima / riaperto

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra | 2,27 ms | 27,20 ms | **12,091× [11,818× – 12,325×]** ↑ | 5 |

### Consolidato · Intervallo · Prima / prima lettura riaperta → Prima / seconda finestra riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Finestra ordinata | 27,20 ms | 26,95 ms | **0,984× [0,983× – 0,995×]** ↓ | 5 |

### Consolidato · Proprietario · Prima / vivo dopo finestra → Prima / prima lettura riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| COUNT | 4,65 ms | 4,59 ms | 0,994× [0,971× – 1,028×] ≈ | 5 |

### Consolidato · Proprietario · Candidato / vivo → Candidato / riaperto

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Prima finestra | 611,12 µs | 26,58 ms | **43,495× [42,030× – 44,615×]** ↑ | 5 |

### Consolidato · Intervallo · Candidato / prima lettura riaperta → Candidato / seconda finestra riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Finestra ordinata | 26,58 ms | 621,96 µs | **0,023× [0,023× – 0,024×]** ↓ | 5 |

### Consolidato · Proprietario · Candidato / vivo dopo finestra → Candidato / prima lettura riaperta

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| COUNT | 49,25 µs | 4,08 ms | **82,944× [70,219× – 87,172×]** ↑ | 5 |

## COUNT e ricerca puntuale ripetuti in isolamento

Fixture canonica viva di 10.000 righe. Il controllo misura le prime sei chiamate di ciascuna interrogazione e 31 ulteriori ripetizioni. Il P90 usa il ventottesimo campione ordinato delle 31 chiamate aggiuntive di ciascun processo.

### 10.000 righe × 3 colonne · Delta · sequenza stock

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 9,73 MiB | 9,69 MiB | **0,995× [0,992× – 0,998×]** ↓ | 5 |
| Picco RSS | 9,73 MiB | 9,69 MiB | **0,995× [0,992× – 0,998×]** ↓ | 5 |
| File principale | 1,41 MiB | 1,41 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 477,42 µs | 72,00 µs | **0,155× [0,139× – 0,399×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,42 µs | 1,21 µs | **0,735× [0,633× – 0,853×]** ↓ | 5 |
| COUNT ripetizione 1 | 8,71 µs | 9,04 µs | 1,009× [0,923× – 1,345×] ≈ | 5 |
| COUNT ripetizione 2 | 1,42 µs | 1,29 µs | **0,853× [0,755× – 0,940×]** ↓ | 5 |
| COUNT ripetizione 3 | 1,12 µs | 1,29 µs | 0,919× [0,278× – 3,402×] ≈ | 5 |
| COUNT ripetizione 4 | 3,67 µs | 958,00 ns | **0,273× [0,195× – 0,778×]** ↓ | 5 |
| COUNT ripetizione 5 | 1,04 µs | 875,00 ns | **0,841× [0,764× – 0,916×]** ↓ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 875,00 ns | 792,00 ns | 0,905× [0,857× – 1,047×] ≈ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 1,08 µs | 2,29 µs | 1,829× [0,339× – 2,391×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 750,00 ns | 708,00 ns | 0,944× [0,888× – 1,055×] ≈ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 3,17 µs | 5,04 µs | 1,438× [0,842× – 1,635×] ≈ | 5 |
| Ricerca puntuale iniziale | 52,25 µs | 52,00 µs | 0,995× [0,762× – 1,058×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 1,21 µs | 1,17 µs | 0,934× [0,889× – 1,036×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 4,92 µs | 4,50 µs | 0,868× [0,551× – 1,448×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 1,33 µs | 1,38 µs | 1,000× [0,878× – 1,161×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 1,21 µs | 1,17 µs | 0,934× [0,889× – 1,036×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 1,08 µs | 1,04 µs | 0,962× [0,885× – 1,125×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 1,00 µs | 1,04 µs | 1,000× [0,885× – 1,088×] ≈ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,00 µs | 959,00 ns | 0,958× [0,884× – 1,000×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 1,12 µs | 1,08 µs | 0,925× [0,800× – 1,039×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 916,00 ns | 916,00 ns | 0,955× [0,936× – 1,048×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 3,42 µs | 5,17 µs | 0,782× [0,212× – 2,403×] ≈ | 5 |

### 10.000 righe × 3 colonne · Delta · ricerca puntuale come prima interrogazione

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 9,42 MiB | 9,44 MiB | 1,002× [1,000× – 1,003×] ≈ | 5 |
| Picco RSS | 9,42 MiB | 9,44 MiB | 1,002× [1,000× – 1,003×] ≈ | 5 |
| File principale | 1,41 MiB | 1,41 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 420,21 µs | 10,58 µs | **0,024× [0,024× – 0,031×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 959,00 ns | 875,00 ns | 0,913× [0,826× – 1,045×] ≈ | 5 |
| COUNT ripetizione 1 | 4,50 µs | 3,12 µs | **0,735× [0,681× – 0,789×]** ↓ | 5 |
| COUNT ripetizione 2 | 1,17 µs | 958,00 ns | **0,822× [0,758× – 0,852×]** ↓ | 5 |
| COUNT ripetizione 3 | 917,00 ns | 833,00 ns | **0,863× [0,818× – 0,954×]** ↓ | 5 |
| COUNT ripetizione 4 | 958,00 ns | 875,00 ns | 0,955× [0,826× – 1,095×] ≈ | 5 |
| COUNT ripetizione 5 | 875,00 ns | 792,00 ns | 0,871× [0,818× – 1,000×] ≈ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 834,00 ns | 792,00 ns | 0,950× [0,857× – 1,000×] ≈ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 917,00 ns | 875,00 ns | 0,954× [0,833× – 1,045×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 750,00 ns | 750,00 ns | 1,000× [0,842× – 1,059×] ≈ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 3,08 µs | 2,08 µs | 0,676× [0,247× – 1,125×] ≈ | 5 |
| Ricerca puntuale iniziale | 118,58 µs | 116,08 µs | 1,007× [0,851× – 1,079×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 1,79 µs | 1,33 µs | 0,727× [0,659× – 1,000×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 10,50 µs | 12,17 µs | 1,197× [0,747× – 1,500×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 1,79 µs | 1,88 µs | 1,022× [0,975× – 2,523×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 1,25 µs | 1,33 µs | 1,032× [0,935× – 3,100×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 4,00 µs | 1,17 µs | **0,323× [0,255× – 0,330×]** ↓ | 5 |
| Ricerca puntuale ripetizione 5 | 1,25 µs | 1,12 µs | **0,900× [0,706× – 0,969×]** ↓ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,04 µs | 1,04 µs | 1,000× [0,919× – 1,173×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 1,17 µs | 1,33 µs | 1,103× [1,000× – 2,500×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 917,00 ns | 917,00 ns | 0,957× [0,954× – 1,143×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 3,46 µs | 4,42 µs | 1,195× [0,964× – 1,559×] ≈ | 5 |

### 10.000 righe × 3 colonne · Consolidato · sequenza stock

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 11,66 MiB | 11,66 MiB | 0,999× [0,996× – 1,003×] ≈ | 5 |
| Picco RSS | 11,66 MiB | 11,66 MiB | 0,999× [0,996× – 1,003×] ≈ | 5 |
| File principale | 3,09 MiB | 3,09 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 485,21 µs | 72,33 µs | **0,151× [0,148× – 0,155×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,46 µs | 1,04 µs | **0,715× [0,657× – 0,964×]** ↓ | 5 |
| COUNT ripetizione 1 | 9,58 µs | 8,92 µs | **0,881× [0,822× – 0,978×]** ↓ | 5 |
| COUNT ripetizione 2 | 1,50 µs | 1,25 µs | 0,833× [0,829× – 2,686×] ≈ | 5 |
| COUNT ripetizione 3 | 3,58 µs | 1,04 µs | **0,291× [0,171× – 0,964×]** ↓ | 5 |
| COUNT ripetizione 4 | 1,08 µs | 958,00 ns | **0,884× [0,740× – 0,920×]** ↓ | 5 |
| COUNT ripetizione 5 | 917,00 ns | 875,00 ns | 1,000× [0,841× – 1,092×] ≈ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 875,00 ns | 834,00 ns | 0,953× [0,810× – 1,105×] ≈ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 2,29 µs | 1,00 µs | 0,891× [0,346× – 1,963×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 708,00 ns | 708,00 ns | 1,000× [0,833× – 1,059×] ≈ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 4,00 µs | 3,83 µs | 0,873× [0,500× – 1,640×] ≈ | 5 |
| Ricerca puntuale iniziale | 78,12 µs | 78,92 µs | 1,022× [0,920× – 1,066×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 1,12 µs | 1,21 µs | 1,038× [1,000× – 1,178×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 4,38 µs | 4,08 µs | 0,895× [0,587× – 1,881×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 1,38 µs | 1,42 µs | 1,000× [0,999× – 2,636×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 1,12 µs | 1,21 µs | 1,038× [1,000× – 1,178×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 1,04 µs | 1,12 µs | 1,075× [0,964× – 1,125×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 1,08 µs | 1,08 µs | 1,000× [0,963× – 1,039×] ≈ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,00 µs | 1,00 µs | 1,039× [0,960× – 1,043×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 1,08 µs | 1,17 µs | 1,120× [0,999× – 2,322×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 916,00 ns | 875,00 ns | 0,957× [0,954× – 1,048×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 3,96 µs | 4,71 µs | 1,661× [0,160× – 1,973×] ≈ | 5 |

### 10.000 righe × 3 colonne · Consolidato · ricerca puntuale come prima interrogazione

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 11,38 MiB | 11,44 MiB | 1,003× [1,000× – 1,010×] ≈ | 5 |
| Picco RSS | 11,38 MiB | 11,44 MiB | 1,003× [1,000× – 1,010×] ≈ | 5 |
| File principale | 3,09 MiB | 3,09 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 434,29 µs | 11,62 µs | **0,027× [0,023× – 0,035×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 959,00 ns | 917,00 ns | 0,956× [0,833× – 1,043×] ≈ | 5 |
| COUNT ripetizione 1 | 4,38 µs | 3,46 µs | 0,776× [0,657× – 1,255×] ≈ | 5 |
| COUNT ripetizione 2 | 1,17 µs | 958,00 ns | **0,821× [0,786× – 0,857×]** ↓ | 5 |
| COUNT ripetizione 3 | 959,00 ns | 834,00 ns | **0,908× [0,833× – 0,912×]** ↓ | 5 |
| COUNT ripetizione 4 | 917,00 ns | 917,00 ns | 0,956× [0,870× – 1,199×] ≈ | 5 |
| COUNT ripetizione 5 | 875,00 ns | 833,00 ns | 0,954× [0,818× – 1,052×] ≈ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 833,00 ns | 792,00 ns | 0,951× [0,850× – 1,052×] ≈ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 917,00 ns | 875,00 ns | 0,954× [0,870× – 1,047×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 708,00 ns | 708,00 ns | 0,941× [0,894× – 1,059×] ≈ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 4,38 µs | 2,67 µs | 0,733× [0,529× – 1,000×] ≈ | 5 |
| Ricerca puntuale iniziale | 151,33 µs | 149,29 µs | 0,980× [0,847× – 1,030×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 1,71 µs | 1,38 µs | 0,842× [0,628× – 1,032×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 10,17 µs | 10,21 µs | 1,008× [0,920× – 1,373×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 1,79 µs | 1,79 µs | 0,907× [0,741× – 2,049×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 3,88 µs | 1,38 µs | 0,355× [0,252× – 1,032×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 1,17 µs | 1,21 µs | 0,935× [0,893× – 1,111×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 1,08 µs | 1,17 µs | 1,074× [0,857× – 1,077×] ≈ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 959,00 ns | 1,00 µs | 1,044× [0,917× – 1,129×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 1,08 µs | 1,21 µs | **1,116× [1,040× – 1,231×]** ↑ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 875,00 ns | 916,00 ns | 1,047× [0,913× – 1,095×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 3,46 µs | 4,29 µs | 1,060× [0,598× – 6,694×] ≈ | 5 |

### 10.000 righe × 30 colonne · Delta · sequenza stock

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 17,12 MiB | 17,12 MiB | 0,999× [0,998× – 1,003×] ≈ | 5 |
| Picco RSS | 17,12 MiB | 17,12 MiB | 0,999× [0,998× – 1,003×] ≈ | 5 |
| File principale | 3,78 MiB | 3,78 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 506,29 µs | 86,25 µs | **0,171× [0,165× – 0,172×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,54 µs | 959,00 ns | **0,606× [0,561× – 0,649×]** ↓ | 5 |
| COUNT ripetizione 1 | 5,42 µs | 4,83 µs | **0,947× [0,831× – 0,959×]** ↓ | 5 |
| COUNT ripetizione 2 | 1,54 µs | 1,21 µs | **0,784× [0,737× – 0,857×]** ↓ | 5 |
| COUNT ripetizione 3 | 1,04 µs | 958,00 ns | **0,913× [0,814× – 0,921×]** ↓ | 5 |
| COUNT ripetizione 4 | 1,04 µs | 917,00 ns | 0,870× [0,328× – 1,044×] ≈ | 5 |
| COUNT ripetizione 5 | 3,71 µs | 791,00 ns | **0,202× [0,173× – 0,799×]** ↓ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 917,00 ns | 792,00 ns | **0,900× [0,826× – 0,954×]** ↓ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 1,04 µs | 1,00 µs | 1,000× [0,815× – 2,241×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 792,00 ns | 708,00 ns | **0,894× [0,888× – 0,947×]** ↓ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 3,00 µs | 3,29 µs | 1,037× [0,658× – 1,705×] ≈ | 5 |
| Ricerca puntuale iniziale | 57,58 µs | 53,79 µs | **0,921× [0,882× – 0,966×]** ↓ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 2,25 µs | 2,04 µs | **0,963× [0,762× – 0,981×]** ↓ | 5 |
| Ricerca puntuale ripetizione 1 | 6,96 µs | 5,79 µs | **0,868× [0,713× – 0,915×]** ↓ | 5 |
| Ricerca puntuale ripetizione 2 | 2,62 µs | 2,50 µs | 0,921× [0,895× – 1,000×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 2,21 µs | 2,04 µs | 0,980× [0,860× – 1,020×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 2,00 µs | 1,96 µs | 0,980× [0,870× – 1,065×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 2,08 µs | 1,92 µs | **0,939× [0,383× – 0,980×]** ↓ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,92 µs | 1,88 µs | 0,959× [0,893× – 1,023×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 2,38 µs | 2,08 µs | 0,772× [0,491× – 1,020×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 1,79 µs | 1,75 µs | 1,000× [0,931× – 1,025×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 6,21 µs | 5,38 µs | 0,982× [0,309× – 1,142×] ≈ | 5 |

### 10.000 righe × 30 colonne · Delta · ricerca puntuale come prima interrogazione

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 16,92 MiB | 16,81 MiB | **0,994× [0,992× – 0,999×]** ↓ | 5 |
| Picco RSS | 16,92 MiB | 16,81 MiB | **0,994× [0,992× – 0,999×]** ↓ | 5 |
| File principale | 3,78 MiB | 3,78 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 433,12 µs | 13,04 µs | **0,030× [0,021× – 0,035×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,04 µs | 875,00 ns | **0,840× [0,690× – 0,912×]** ↓ | 5 |
| COUNT ripetizione 1 | 4,46 µs | 3,46 µs | 0,769× [0,696× – 1,215×] ≈ | 5 |
| COUNT ripetizione 2 | 1,17 µs | 958,00 ns | **0,822× [0,758× – 0,923×]** ↓ | 5 |
| COUNT ripetizione 3 | 1,00 µs | 833,00 ns | **0,825× [0,792× – 0,875×]** ↓ | 5 |
| COUNT ripetizione 4 | 958,00 ns | 834,00 ns | **0,857× [0,715× – 0,954×]** ↓ | 5 |
| COUNT ripetizione 5 | 958,00 ns | 750,00 ns | **0,857× [0,180× – 0,871×]** ↓ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 917,00 ns | 791,00 ns | **0,851× [0,750× – 0,905×]** ↓ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 1,00 µs | 833,00 ns | **0,834× [0,731× – 0,954×]** ↓ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 750,00 ns | 708,00 ns | **0,941× [0,761× – 0,999×]** ↓ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 1,04 µs | 916,00 ns | 0,909× [0,305× – 4,284×] ≈ | 5 |
| Ricerca puntuale iniziale | 140,25 µs | 129,00 µs | 0,920× [0,826× – 1,051×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 2,58 µs | 2,75 µs | 1,038× [0,788× – 1,206×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 7,67 µs | 7,50 µs | 1,005× [0,840× – 1,122×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 3,04 µs | 2,88 µs | **0,904× [0,464× – 0,985×]** ↓ | 5 |
| Ricerca puntuale ripetizione 3 | 2,42 µs | 2,25 µs | 0,914× [0,903× – 1,059×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 2,17 µs | 4,04 µs | 1,042× [0,752× – 2,812×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 2,08 µs | 2,29 µs | 0,965× [0,303× – 1,280×] ≈ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,96 µs | 1,83 µs | **0,957× [0,936× – 0,999×]** ↓ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 3,75 µs | 2,08 µs | 0,554× [0,479× – 1,804×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 1,83 µs | 1,75 µs | 0,977× [0,933× – 1,000×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 5,92 µs | 4,79 µs | 0,943× [0,662× – 2,068×] ≈ | 5 |

### 10.000 righe × 30 colonne · Consolidato · sequenza stock

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 17,72 MiB | 17,66 MiB | **0,996× [0,994× – 0,997×]** ↓ | 5 |
| Picco RSS | 17,72 MiB | 17,66 MiB | **0,996× [0,994× – 0,997×]** ↓ | 5 |
| File principale | 8,00 MiB | 8,00 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 524,33 µs | 97,17 µs | **0,187× [0,148× – 0,192×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,46 µs | 1,00 µs | 0,649× [0,629× – 1,040×] ≈ | 5 |
| COUNT ripetizione 1 | 5,54 µs | 4,79 µs | 0,917× [0,663× – 1,000×] ≈ | 5 |
| COUNT ripetizione 2 | 1,50 µs | 1,29 µs | **0,861× [0,707× – 0,886×]** ↓ | 5 |
| COUNT ripetizione 3 | 1,04 µs | 959,00 ns | 0,921× [0,880× – 1,039×] ≈ | 5 |
| COUNT ripetizione 4 | 4,54 µs | 916,00 ns | 0,202× [0,156× – 1,130×] ≈ | 5 |
| COUNT ripetizione 5 | 1,04 µs | 875,00 ns | **0,840× [0,678× – 0,958×]** ↓ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 875,00 ns | 917,00 ns | 1,048× [0,809× – 1,101×] ≈ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 1,00 µs | 2,12 µs | 2,039× [0,834× – 2,590×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 750,00 ns | 750,00 ns | 0,948× [0,896× – 1,117×] ≈ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 3,96 µs | 4,12 µs | 0,903× [0,684× – 1,547×] ≈ | 5 |
| Ricerca puntuale iniziale | 215,29 µs | 224,25 µs | 1,029× [0,967× – 1,063×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 2,46 µs | 2,25 µs | 0,949× [0,797× – 1,387×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 6,46 µs | 5,71 µs | 0,958× [0,680× – 1,062×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 2,54 µs | 2,54 µs | 1,000× [0,949× – 1,887×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 2,12 µs | 2,21 µs | 1,039× [0,921× – 1,118×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 2,08 µs | 2,04 µs | 0,943× [0,920× – 2,533×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 4,38 µs | 2,08 µs | **0,561× [0,361× – 1,000×]** ↓ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,96 µs | 1,88 µs | 0,957× [0,938× – 1,023×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 2,21 µs | 2,12 µs | 0,865× [0,573× – 1,062×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 1,79 µs | 1,75 µs | 0,999× [0,933× – 1,025×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 4,29 µs | 3,67 µs | 0,854× [0,324× – 1,544×] ≈ | 5 |

### 10.000 righe × 30 colonne · Consolidato · ricerca puntuale come prima interrogazione

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| RSS | 17,50 MiB | 17,45 MiB | 0,998× [0,995× – 1,004×] ≈ | 5 |
| Picco RSS | 17,50 MiB | 17,45 MiB | 0,998× [0,995× – 1,004×] ≈ | 5 |
| File principale | 8,00 MiB | 8,00 MiB | 1,000× [1,000× – 1,000×] = | 5 |
| COUNT iniziale | 446,38 µs | 11,46 µs | **0,026× [0,019× – 0,031×]** ↓ | 5 |
| COUNT mediana delle prime cinque ripetizioni | 1,04 µs | 875,00 ns | **0,840× [0,703× – 0,956×]** ↓ | 5 |
| COUNT ripetizione 1 | 4,75 µs | 3,21 µs | 0,684× [0,640× – 1,185×] ≈ | 5 |
| COUNT ripetizione 2 | 1,25 µs | 917,00 ns | **0,767× [0,710× – 0,815×]** ↓ | 5 |
| COUNT ripetizione 3 | 1,00 µs | 834,00 ns | **0,834× [0,800× – 0,954×]** ↓ | 5 |
| COUNT ripetizione 4 | 959,00 ns | 875,00 ns | **0,913× [0,826× – 0,956×]** ↓ | 5 |
| COUNT ripetizione 5 | 1,04 µs | 792,00 ns | 0,841× [0,667× – 1,052×] ≈ | 5 |
| COUNT mediana delle 31 chiamate aggiuntive | 917,00 ns | 791,00 ns | **0,864× [0,818× – 0,952×]** ↓ | 5 |
| COUNT P90 delle 31 chiamate aggiuntive | 1,00 µs | 875,00 ns | 0,875× [0,801× – 1,047×] ≈ | 5 |
| COUNT minimo delle 31 chiamate aggiuntive | 750,00 ns | 667,00 ns | **0,889× [0,843× – 0,941×]** ↓ | 5 |
| COUNT massimo delle 31 chiamate aggiuntive | 1,04 µs | 959,00 ns | 0,920× [0,195× – 2,454×] ≈ | 5 |
| Ricerca puntuale iniziale | 323,62 µs | 308,04 µs | 0,970× [0,934× – 1,011×] ≈ | 5 |
| Ricerca puntuale mediana delle prime cinque ripetizioni | 2,71 µs | 2,62 µs | 1,000× [0,500× – 1,275×] ≈ | 5 |
| Ricerca puntuale ripetizione 1 | 9,04 µs | 8,29 µs | 0,922× [0,698× – 1,093×] ≈ | 5 |
| Ricerca puntuale ripetizione 2 | 2,83 µs | 2,75 µs | 0,971× [0,446× – 2,046×] ≈ | 5 |
| Ricerca puntuale ripetizione 3 | 2,21 µs | 2,29 µs | 0,981× [0,390× – 1,078×] ≈ | 5 |
| Ricerca puntuale ripetizione 4 | 2,33 µs | 2,17 µs | 1,083× [0,382× – 2,354×] ≈ | 5 |
| Ricerca puntuale ripetizione 5 | 2,08 µs | 2,21 µs | 1,019× [0,452× – 1,192×] ≈ | 5 |
| Ricerca puntuale mediana delle 31 chiamate aggiuntive | 1,92 µs | 1,96 µs | 1,001× [0,979× – 1,045×] ≈ | 5 |
| Ricerca puntuale P90 delle 31 chiamate aggiuntive | 2,25 µs | 2,33 µs | 1,125× [0,644× – 1,607×] ≈ | 5 |
| Ricerca puntuale minimo delle 31 chiamate aggiuntive | 1,83 µs | 1,83 µs | 1,000× [0,955× – 1,047×] ≈ | 5 |
| Ricerca puntuale massimo delle 31 chiamate aggiuntive | 6,67 µs | 6,62 µs | 0,898× [0,756× – 1,721×] ≈ | 5 |

## Confini del controllo JOIN

100.000 righe × 30 colonne, 5 coppie per layout e preparazione. Il JOIN isolato e il JOIN dopo la finestra misurano preparazioni distinte.

## Controllo JOIN isolato

### Delta · Versione · Prima / solo JOIN → Candidato / solo JOIN

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 17,45 ms | 15,65 ms | **0,897× [0,842× – 0,944×]** ↓ | 5 |
| Riapertura | 5,50 ms | 4,80 ms | 0,837× [0,601× – 1,125×] ≈ | 5 |
| RSS | 6,83 MiB | 6,83 MiB | 1,002× [0,995× – 1,005×] ≈ | 5 |
| Picco RSS | 6,83 MiB | 6,83 MiB | 1,002× [0,995× – 1,005×] ≈ | 5 |

### Delta · Versione · Prima / dopo finestra → Candidato / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 114,58 µs | 110,25 µs | 0,971× [0,791× – 1,091×] ≈ | 5 |
| Riapertura | 4,92 ms | 4,76 ms | 0,941× [0,830× – 1,188×] ≈ | 5 |
| RSS | 7,05 MiB | 7,03 MiB | 1,000× [0,993× – 1,004×] ≈ | 5 |
| Picco RSS | 7,05 MiB | 7,03 MiB | 1,000× [0,993× – 1,004×] ≈ | 5 |

### Delta · Preparazione · Prima / solo JOIN → Prima / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 17,45 ms | 114,58 µs | **0,006× [0,005× – 0,007×]** ↓ | 5 |
| Riapertura | 5,50 ms | 4,92 ms | 0,895× [0,573× – 1,100×] ≈ | 5 |
| RSS | 6,83 MiB | 7,05 MiB | **1,032× [1,023× – 1,037×]** ↑ | 5 |
| Picco RSS | 6,83 MiB | 7,05 MiB | **1,032× [1,023× – 1,037×]** ↑ | 5 |

### Delta · Preparazione · Candidato / solo JOIN → Candidato / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 15,65 ms | 110,25 µs | **0,006× [0,006× – 0,007×]** ↓ | 5 |
| Riapertura | 4,80 ms | 4,76 ms | 0,962× [0,883× – 1,132×] ≈ | 5 |
| RSS | 6,83 MiB | 7,03 MiB | **1,030× [1,021× – 1,037×]** ↑ | 5 |
| Picco RSS | 6,83 MiB | 7,03 MiB | **1,030× [1,021× – 1,037×]** ↑ | 5 |

### Consolidato · Versione · Prima / solo JOIN → Candidato / solo JOIN

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 25,12 ms | 22,75 ms | **0,908× [0,865× – 0,947×]** ↓ | 5 |
| Riapertura | 5,07 ms | 4,54 ms | 0,860× [0,726× – 1,104×] ≈ | 5 |
| RSS | 7,00 MiB | 6,98 MiB | 0,996× [0,991× – 1,002×] ≈ | 5 |
| Picco RSS | 7,00 MiB | 6,98 MiB | 0,996× [0,991× – 1,002×] ≈ | 5 |

### Consolidato · Versione · Prima / dopo finestra → Candidato / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 116,38 µs | 120,83 µs | 1,064× [0,990× – 1,152×] ≈ | 5 |
| Riapertura | 4,78 ms | 4,80 ms | 1,004× [0,914× – 1,030×] ≈ | 5 |
| RSS | 7,69 MiB | 7,69 MiB | 1,000× [0,998× – 1,004×] ≈ | 5 |
| Picco RSS | 7,69 MiB | 7,69 MiB | 1,000× [0,998× – 1,004×] ≈ | 5 |

### Consolidato · Preparazione · Prima / solo JOIN → Prima / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 25,12 ms | 116,38 µs | **0,005× [0,004× – 0,005×]** ↓ | 5 |
| Riapertura | 5,07 ms | 4,78 ms | 0,947× [0,849× – 1,032×] ≈ | 5 |
| RSS | 7,00 MiB | 7,69 MiB | **1,098× [1,096× – 1,098×]** ↑ | 5 |
| Picco RSS | 7,00 MiB | 7,69 MiB | **1,098× [1,096× – 1,098×]** ↑ | 5 |

### Consolidato · Preparazione · Candidato / solo JOIN → Candidato / dopo finestra

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| JOIN | 22,75 ms | 120,83 µs | **0,005× [0,005× – 0,006×]** ↓ | 5 |
| Riapertura | 4,54 ms | 4,80 ms | 0,984× [0,931× – 1,344×] ≈ | 5 |
| RSS | 6,98 MiB | 7,69 MiB | **1,101× [1,094× – 1,105×]** ↑ | 5 |
| Picco RSS | 6,98 MiB | 7,69 MiB | **1,101× [1,094× – 1,105×]** ↑ | 5 |

## Pianificazione privata e pubblicazione durevole

### 1.000 righe × 30 colonne

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Staging | 1,02 ms | 1,10 ms | 1,086× [0,966× – 1,229×] ≈ | 5 |
| RSS dopo staging | 5,56 MiB | 5,56 MiB | 1,000× [0,997× – 1,008×] ≈ | 5 |
| Picco RSS dopo staging | 5,56 MiB | 5,56 MiB | 1,000× [0,997× – 1,008×] ≈ | 5 |
| Pianificazione | 1,08 ms | 1,13 ms | **1,055× [1,009× – 1,172×]** ↑ | 5 |
| RSS dopo pianificazione | 7,34 MiB | 7,33 MiB | 0,998× [0,994× – 1,002×] ≈ | 5 |
| Picco RSS dopo pianificazione | 7,34 MiB | 7,33 MiB | 0,998× [0,994× – 1,002×] ≈ | 5 |
| Pubblicazione durevole | 16,82 ms | 15,46 ms | **0,947× [0,772× – 0,987×]** ↓ | 5 |
| RSS dopo pubblicazione | 7,41 MiB | 7,36 MiB | **0,994× [0,992× – 0,998×]** ↓ | 5 |
| Picco RSS dopo pubblicazione | 7,41 MiB | 7,36 MiB | **0,994× [0,992× – 0,998×]** ↓ | 5 |
| Pianificazione + pubblicazione | 17,90 ms | 17,06 ms | 0,953× [0,785× – 1,000×] ≈ | 5 |
| Numero di pagine | 31 | 31 | 1,000× [1,000× – 1,000×] = | 5 |
| File principale | 528,00 KiB | 528,00 KiB | 1,000× [1,000× – 1,000×] = | 5 |

### 100.000 righe × 30 colonne

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Staging | 52,38 ms | 53,08 ms | 1,003× [0,932× – 1,028×] ≈ | 5 |
| RSS dopo staging | 5,66 MiB | 5,64 MiB | **0,997× [0,997× – 0,997×]** ↓ | 5 |
| Picco RSS dopo staging | 5,66 MiB | 5,64 MiB | **0,997× [0,997× – 0,997×]** ↓ | 5 |
| Pianificazione | 66,13 ms | 66,26 ms | 0,997× [0,925× – 1,166×] ≈ | 5 |
| RSS dopo pianificazione | 10,58 MiB | 10,53 MiB | **0,996× [0,993× – 0,997×]** ↓ | 5 |
| Picco RSS dopo pianificazione | 10,58 MiB | 10,53 MiB | **0,996× [0,993× – 0,997×]** ↓ | 5 |
| Pubblicazione durevole | 58,59 ms | 62,49 ms | 1,075× [0,958× – 1,335×] ≈ | 5 |
| RSS dopo pubblicazione | 11,03 MiB | 10,97 MiB | **0,996× [0,993× – 0,996×]** ↓ | 5 |
| Picco RSS dopo pubblicazione | 11,03 MiB | 10,97 MiB | **0,996× [0,993× – 0,996×]** ↓ | 5 |
| Pianificazione + pubblicazione | 127,16 ms | 128,96 ms | 1,014× [0,975× – 1,243×] ≈ | 5 |
| Numero di pagine | 2.277 | 2.277 | 1,000× [1,000× – 1,000×] = | 5 |
| File principale | 35,61 MiB | 35,61 MiB | 1,000× [1,000× – 1,000×] = | 5 |

### 1.000.000 righe × 30 colonne

| Misura | Prima | Dopo | Rapporto appaiato [min–max] | Coppie |
| --- | ---: | ---: | ---: | ---: |
| Staging | 533,32 ms | 527,28 ms | 0,990× [0,980× – 1,001×] ≈ | 3 |
| RSS dopo staging | 5,66 MiB | 5,64 MiB | 0,997× [0,997× – 1,000×] ≈ | 3 |
| Picco RSS dopo staging | 5,66 MiB | 5,66 MiB | 1,000× [0,997× – 1,000×] ≈ | 3 |
| Pianificazione | 654,25 ms | 676,86 ms | 1,046× [0,998× – 1,055×] ≈ | 3 |
| RSS dopo pianificazione | 10,72 MiB | 10,67 MiB | **0,996× [0,993× – 0,997×]** ↓ | 3 |
| Picco RSS dopo pianificazione | 10,72 MiB | 10,67 MiB | **0,996× [0,993× – 0,997×]** ↓ | 3 |
| Pubblicazione durevole | 450,05 ms | 456,15 ms | 1,123× [0,872× – 1,134×] ≈ | 3 |
| RSS dopo pubblicazione | 11,11 MiB | 11,05 MiB | **0,994× [0,993× – 0,996×]** ↓ | 3 |
| Picco RSS dopo pubblicazione | 11,11 MiB | 11,05 MiB | **0,994× [0,993× – 0,996×]** ↓ | 3 |
| Pianificazione + pubblicazione | 1,09 s | 1,14 s | 1,050× [0,969× – 1,083×] ≈ | 3 |
| Numero di pagine | 22.713 | 22.713 | 1,000× [1,000× – 1,000×] = | 3 |
| File principale | 354,92 MiB | 354,92 MiB | 1,000× [1,000× – 1,000×] = | 3 |
