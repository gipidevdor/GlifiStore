# Consolidamento incrementale dei gruppi colonnari a coordinate miste

24 osservazioni native indipendenti, 3 coppie per profilo, due revisioni GlifiStore Release arm64.

Il carico parte da un segmento fisico di otto colonne con chiave primaria BIGINT, BOOLEAN nullable, DATE, DECIMAL(8,2) nullable, TIMESTAMP(3), TIME(0), INTERVAL YEAR TO MONTH e BIGINT interamente NULL. Si aggiungono 32 righe con una transazione prima del secondo consolidamento. Le dimensioni finali sono 7.199, 10.000, 100.000 e 1.000.000 righe. Il primo profilo attraversa la soglia di geometria packed, attivando la ricostruzione completa. I tre profili successivi ammettono la conservazione dei gruppi immutati. Entrambe le revisioni usano il consolidamento paginato esplicitamente abilitato e la durabilità ordinaria.

L'intervallo misurato copre il secondo consolidamento pubblico, dalla preparazione alla pubblicazione durevole. Caricamento, primo consolidamento, append, verifica del predecessore e controlli dopo riapertura sono esterni all'intervallo. Il probe osserva tutti i locatori prima della misura e verifica tutte le celle dopo riapertura con la formula deterministica. Controlla inoltre ogni identità e versione, il riferimento dell'indice, la revisione logica e i riferimenti dei gruppi precedenti. Il percorso incrementale mantiene la verifica dei gruppi puliti e costruisce gli scratch e le immagini dei soli gruppi sporchi.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-raw.jsonl) · [CSV completo](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-summary.csv) · [Ambiente e identità](mixed-environment.json) · [Comandi](mixed-commands.jsonl)

## Sintesi per profilo

| Righe | Geometria | Gruppi sporchi | Gruppi puliti riutilizzati | Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 7.199 | Ricostruzione completa | 2 | 0/3 | 22,839 → 15,911 | 43 → 43 | 1,902 → 1,945 | 11,406 → 13,688 | 0,754× |
| 10.000 | Incrementale | 1 | 5/5 | 24,856 → 14,483 | 55 → 10 | 2,484 → 0,305 | 11,906 → 11,859 | 0,561× |
| 100.000 | Incrementale | 1 | 55/55 | 153,828 → 36,807 | 488 → 11 | 29,891 → 0,379 | 14,609 → 16,781 | 0,239× |
| 1.000.000 | Incrementale | 1 | 558/558 | 1.350,034 → 247,518 | 4.838 → 11 | 302,516 → 0,238 | 14,672 → 17,031 | 0,182× |

## Risultati completi

Le celle riportano le mediane per revisione. Il rapporto è la mediana dei rapporti candidato/precedente delle coppie indipendenti. Il trattino indica un denominatore nullo. Il picco RSS include la preparazione già completata. L'incremento rispetto alla misura precedente descrive il nuovo massimo osservato, inclusi gli overhead di processo. I byte attribuiti dal sistema, il picco di memoria e l'estensione del main sono grandezze distinte. La misura delle scritture si riferisce al processo e all'intervallo strumentato.

### 7.199 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 22,839 | 15,911 | 0,754× |
| File principale prima | MiB | 3,250 | 3,250 | 1,000× |
| File principale dopo | MiB | 3,922 | 3,922 | 1,000× |
| Pagine aggiunte al file principale | pagine | 43 | 43 | 1,000× |
| Versioni di riga conservate | righe | 0 | 0 | — |
| Gruppi interessati dall’append | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti puliti | gruppi | 3 | 3 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 0 | — |
| Scritture attribuite dal sistema | MiB | 1,902 | 1,945 | 1,023× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 10,363 | 4,695 | 0,456× |
| RSS corrente dopo consolidamento | MiB | 11,406 | 13,688 | 1,200× |
| Picco RSS fino alla fine del consolidamento | MiB | 11,406 | 13,688 | 1,200× |
| Picco RSS prima del consolidamento | MiB | 11,391 | 13,188 | 1,161× |
| Incremento del picco RSS | MiB | 0,047 | 0,500 | 10,667× |

### 10.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 24,856 | 14,483 | 0,561× |
| File principale prima | MiB | 3,328 | 3,328 | 1,000× |
| File principale dopo | MiB | 4,188 | 3,484 | 0,832× |
| Pagine aggiunte al file principale | pagine | 55 | 10 | 0,182× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 5 | 5 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 5 | — |
| Scritture attribuite dal sistema | MiB | 2,484 | 0,305 | 0,123× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 13,720 | 3,384 | 0,246× |
| RSS corrente dopo consolidamento | MiB | 11,906 | 11,859 | 0,996× |
| Picco RSS fino alla fine del consolidamento | MiB | 11,906 | 11,859 | 0,996× |
| Picco RSS prima del consolidamento | MiB | 11,828 | 11,812 | 0,999× |
| Incremento del picco RSS | MiB | 0,062 | 0,047 | 0,750× |

### 100.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 153,828 | 36,807 | 0,239× |
| File principale prima | MiB | 28,828 | 28,828 | 1,000× |
| File principale dopo | MiB | 36,453 | 29,000 | 0,796× |
| Pagine aggiunte al file principale | pagine | 488 | 11 | 0,023× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 55 | 55 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 55 | — |
| Scritture attribuite dal sistema | MiB | 29,891 | 0,379 | 0,013× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 134,203 | 24,097 | 0,185× |
| RSS corrente dopo consolidamento | MiB | 14,609 | 16,781 | 1,147× |
| Picco RSS fino alla fine del consolidamento | MiB | 14,609 | 16,781 | 1,147× |
| Picco RSS prima del consolidamento | MiB | 14,578 | 16,688 | 1,146× |
| Incremento del picco RSS | MiB | 0,031 | 0,078 | 2,000× |

### 1.000.000 righe × 8 colonne, 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 1.350,034 | 247,518 | 0,182× |
| File principale prima | MiB | 284,891 | 284,891 | 1,000× |
| File principale dopo | MiB | 360,484 | 285,062 | 0,791× |
| Pagine aggiunte al file principale | pagine | 4.838 | 11 | 0,002× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi interessati dall’append | gruppi | 1 | 1 | 1,000× |
| Gruppi precedenti puliti | gruppi | 558 | 558 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 558 | — |
| Scritture attribuite dal sistema | MiB | 302,516 | 0,238 | 0,001× |
| Letture attribuite dal sistema | MiB | 0,023 | 0,000 | — |
| CPU | ms | 1.313,023 | 235,101 | 0,179× |
| RSS corrente dopo consolidamento | MiB | 14,672 | 17,031 | 1,162× |
| Picco RSS fino alla fine del consolidamento | MiB | 14,672 | 17,031 | 1,162× |
| Picco RSS prima del consolidamento | MiB | 14,594 | 16,891 | 1,157× |
| Incremento del picco RSS | MiB | 0,031 | 0,141 | 4,000× |

La qualificazione riguarda identità dense, le coordinate esatte e NULL del profilo, il proprietario verificato e la geometria osservata. L'estensione copre il consolidamento paginato esplicito. TEXT e REAL colonnari, mutazioni miste con conservazione generalizzata dei segmenti, consolidamento incrementale a più segmenti e politiche adattive in background restano punti aperti.

