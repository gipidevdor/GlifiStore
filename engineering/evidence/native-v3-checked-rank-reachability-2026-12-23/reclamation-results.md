# Reclamation incrementale per sottografo immutato

[CSV completo](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/reclamation-raw.jsonl) · [Comandi](reclamation-commands.jsonl) · [Identità probe](reclamation-probe-identity.json)

Ogni coppia parte dalla copia byte per byte dello stesso file precedente, con 30 colonne. Il primo censimento recupera 255 pagine; una successiva INSERT disgiunta da 1 MiB consuma crediti, quindi il secondo censimento misura il riuso della prova completa di un sottografo. Tutte le celle e il payload sono verificati dopo riapertura, con file finale e WAL identici. Le metriche di I/O sono attribuite al processo, e il picco RSS include la storia del processo. Il riferimento è la stessa operazione sulla revisione precedente.

40 osservazioni native accettate. Le due fasi temporizzate sono distinte.

| Righe | Freddo prima (ms) | Freddo dopo (ms) | Dopo modifica prima (ms) | Dopo modifica dopo (ms) | Pagine recuperate nel secondo censimento |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 128 | 21,507 | 19,212 | 12,735 | 13,537 | 73 |
| 10,000 | 24,149 | 24,142 | 16,651 | 12,642 | 73 |
| 100,000 | 56,354 | 59,512 | 51,593 | 14,565 | 73 |
| 999,999 | 398,238 | 392,235 | 392,098 | 13,655 | 73 |

## 128 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 21,507 | 19,212 | 0,917 [0,872; 1,000] |
| CPU | ms | 3,245 | 3,281 | 1,006 [0,969; 1,095] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,156 | 10,156 | 1,000 [0,998; 1,002] |

## 128 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 12,735 | 13,537 | 0,998 [0,990; 1,086] |
| CPU | ms | 2,087 | 2,174 | 1,033 [0,980; 1,065] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,078 | 18,125 | 1,002 [1,001; 1,003] |

## 10,000 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 24,149 | 24,142 | 0,980 [0,782; 1,070] |
| CPU | ms | 6,968 | 7,022 | 1,027 [0,900; 1,158] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,188 | 10,203 | 1,002 [1,002; 1,002] |

## 10,000 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 16,651 | 12,642 | 0,760 [0,699; 0,805] |
| CPU | ms | 5,732 | 2,027 | 0,360 [0,335; 0,390] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,125 | 18,172 | 1,003 [1,002; 1,003] |

## 100,000 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 56,354 | 59,512 | 1,044 [0,947; 1,083] |
| CPU | ms | 40,697 | 40,628 | 0,997 [0,925; 1,048] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,188 | 10,203 | 1,002 [1,000; 1,003] |

## 100,000 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 51,593 | 14,565 | 0,273 [0,259; 0,293] |
| CPU | ms | 39,507 | 2,068 | 0,051 [0,048; 0,057] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,332 | 2,332 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 18,125 | 18,172 | 1,003 [1,001; 1,003] |

## 999,999 righe — Primo censimento a freddo

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 398,238 | 392,235 | 0,987 [0,959; 1,023] |
| CPU | ms | 379,660 | 372,692 | 0,986 [0,954; 1,017] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 8,023 | 8,023 | 1,000 [1,000; 1,000] |
| Picco RSS processo | MiB | 10,219 | 10,266 | 1,005 [1,002; 1,006] |

## 999,999 righe — Censimento dopo modifica disgiunta

| Indicatore | Unità | Prima (mediana) | Dopo (mediana) | Rapporto appaiato mediano [min; max] |
| --- | --- | ---: | ---: | ---: |
| Latenza | ms | 392,098 | 13,655 | 0,035 [0,031; 0,041] |
| CPU | ms | 379,971 | 2,141 | 0,006 [0,006; 0,006] |
| Letture attribuite | MiB | 0,000 | 0,000 | — |
| Scritture attribuite | MiB | 2,344 | 2,332 | 0,995 [0,995; 0,995] |
| Picco RSS processo | MiB | 18,156 | 18,250 | 1,005 [1,001; 1,007] |
