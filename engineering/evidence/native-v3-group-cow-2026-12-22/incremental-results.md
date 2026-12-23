# Consolidamento incrementale di gruppi colonnari V3

60 osservazioni native indipendenti, 5 coppie per profilo, due revisioni GlifiStore Release arm64.

La misura parte da un segmento fisico BIGINT nonnullable di otto colonne, con chiave primaria e quattro partecipanti massimi per batch. Le transazioni puntuali modificano una riga per ciascuno di uno o quattro gruppi su prefisso pienamente consolidato. Segue un append sparso esplicito di 32 righe. Le dimensioni finali sono 10.000, 100.000 e 1.000.000 righe. Il probe verifica prima della misura i locatori fisici effettivi del predecessore, incluse tutte le righe overlay e il suffisso, e conserva esattamente il main e il WAL vuoto. Il contratto di UPDATE puntuale su segmenti del motore precedente ammette il prefisso completamente consolidato; un UPDATE dopo l'append può demuovere la rappresentazione fisica. L'append di 32 righe segue il limite ammesso delle mutazioni strutturali sparse.

Il confronto temporale copre l'intera seconda consolidazione pubblica, inclusa la pubblicazione durevole. La preparazione iniziale, la cattura del predecessore e gli oracoli sono fuori dall'intervallo. Tutte le celle vengono confrontate con la formula indipendente dopo riapertura. Il probe controlla inoltre l'identità delle righe, la versione logica, la radice della chiave primaria e le coordinate PageRef di ogni gruppo preesistente osservato. Nel candidato ogni gruppo pulito conserva i propri riferimenti e ogni versione di riga; i gruppi sporchi sono riscritti. Le due revisioni usano entrambe la modalità di consolidamento paginata esplicitamente abilitata e la durabilità ordinaria. Il nuovo percorso conserva la scansione di validazione dei gruppi raggiunti e limita la ricostruzione delle celle ai gruppi sporchi.

[Osservazioni](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/incremental-raw.jsonl) · [CSV completo](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/incremental-summary.csv) · [Ambiente e identità](incremental-environment.json) · [Comandi](incremental-commands.jsonl)

## Sintesi per profilo

| Righe | Gruppi con UPDATE | Gruppi sporchi effettivi | Gruppi puliti riutilizzati | Consolidamento prima → dopo (ms) | Pagine aggiunte prima → dopo | Scritture prima → dopo (MiB) | Picco RSS prima → dopo (MiB) | Rapporto appaiato durata |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10.000 | 1 | 2 | 4/4 | 14,642 → 14,450 | 50 → 15 | 2,301 → 0,555 | 10,828 → 10,844 | 0,925× |
| 10.000 | 4 | 5 | 1/1 | 15,593 → 13,622 | 50 → 30 | 2,301 → 1,336 | 10,766 → 10,875 | 0,872× |
| 100.000 | 1 | 2 | 54/54 | 38,202 → 19,508 | 432 → 15 | 26,426 → 0,605 | 17,188 → 17,250 | 0,495× |
| 100.000 | 4 | 5 | 51/51 | 39,964 → 21,888 | 432 → 30 | 26,426 → 1,387 | 17,109 → 17,266 | 0,520× |
| 1.000.000 | 1 | 2 | 557/557 | 304,425 → 111,902 | 4.280 → 18 | 268,574 → 0,559 | 17,375 → 17,391 | 0,371× |
| 1.000.000 | 4 | 5 | 554/554 | 299,862 → 112,658 | 4.280 → 33 | 268,574 → 1,594 | 17,344 → 17,391 | 0,375× |

## Risultati completi

Le celle sono mediane per revisione. Il rapporto è la mediana dei rapporti candidato/precedente delle coppie indipendenti. Il trattino indica un denominatore nullo. L'RSS di picco include la preparazione già completata; l'incremento rispetto alla misura precedente descrive il nuovo massimo osservato, inclusi gli overhead di processo. I byte attribuiti dal sistema e l'estensione del main sono grandezze distinte. I dati non misurano scritture fisiche del dispositivo.

### 10.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 14,642 | 14,450 | 0,925× |
| File principale prima | MiB | 2,031 | 2,031 | 1,000× |
| File principale dopo | MiB | 2,812 | 2,266 | 0,806× |
| Pagine aggiunte al file principale | pagine | 50 | 15 | 0,300× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 4 | 4 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 4 | — |
| Scritture attribuite dal sistema | MiB | 2,301 | 0,555 | 0,241× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 3,134 | 2,223 | 0,703× |
| RSS corrente dopo consolidamento | MiB | 10,828 | 10,844 | 1,001× |
| Picco RSS fino alla fine del consolidamento | MiB | 10,828 | 10,844 | 1,001× |
| Picco RSS prima del consolidamento | MiB | 10,688 | 10,703 | 1,001× |
| Incremento del picco RSS | MiB | 0,141 | 0,109 | 1,000× |

### 10.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 15,593 | 13,622 | 0,872× |
| File principale prima | MiB | 2,078 | 2,078 | 1,000× |
| File principale dopo | MiB | 2,859 | 2,547 | 0,891× |
| Pagine aggiunte al file principale | pagine | 50 | 30 | 0,600× |
| Versioni di riga conservate | righe | 0 | 10.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 1 | 1 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 1 | — |
| Scritture attribuite dal sistema | MiB | 2,301 | 1,336 | 0,581× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 3,259 | 2,975 | 0,933× |
| RSS corrente dopo consolidamento | MiB | 10,766 | 10,875 | 1,006× |
| Picco RSS fino alla fine del consolidamento | MiB | 10,766 | 10,875 | 1,006× |
| Picco RSS prima del consolidamento | MiB | 10,641 | 10,781 | 1,013× |
| Incremento del picco RSS | MiB | 0,125 | 0,062 | 0,600× |

### 100.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 38,202 | 19,508 | 0,495× |
| File principale prima | MiB | 16,188 | 16,188 | 1,000× |
| File principale dopo | MiB | 22,938 | 16,422 | 0,716× |
| Pagine aggiunte al file principale | pagine | 432 | 15 | 0,035× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 54 | 54 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 54 | — |
| Scritture attribuite dal sistema | MiB | 26,426 | 0,605 | 0,023× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 26,455 | 10,990 | 0,415× |
| RSS corrente dopo consolidamento | MiB | 17,188 | 17,250 | 1,004× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,188 | 17,250 | 1,004× |
| Picco RSS prima del consolidamento | MiB | 17,062 | 17,125 | 1,004× |
| Incremento del picco RSS | MiB | 0,125 | 0,125 | 1,143× |

### 100.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 39,964 | 21,888 | 0,520× |
| File principale prima | MiB | 16,234 | 16,234 | 1,000× |
| File principale dopo | MiB | 22,984 | 16,703 | 0,727× |
| Pagine aggiunte al file principale | pagine | 432 | 30 | 0,069× |
| Versioni di riga conservate | righe | 0 | 100.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 51 | 51 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 51 | — |
| Scritture attribuite dal sistema | MiB | 26,426 | 1,387 | 0,052× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 26,501 | 11,734 | 0,443× |
| RSS corrente dopo consolidamento | MiB | 17,109 | 17,266 | 1,008× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,109 | 17,266 | 1,008× |
| Picco RSS prima del consolidamento | MiB | 17,016 | 17,156 | 1,008× |
| Incremento del picco RSS | MiB | 0,094 | 0,109 | 1,167× |

### 1.000.000 righe × 8 colonne, 1 gruppo con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 304,425 | 111,902 | 0,371× |
| File principale prima | MiB | 161,922 | 161,922 | 1,000× |
| File principale dopo | MiB | 228,797 | 162,203 | 0,709× |
| Pagine aggiunte al file principale | pagine | 4.280 | 18 | 0,004× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi da riscrivere | gruppi | 2 | 2 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 557 | 557 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 557 | — |
| Scritture attribuite dal sistema | MiB | 268,574 | 0,559 | 0,002× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 273,918 | 100,505 | 0,369× |
| RSS corrente dopo consolidamento | MiB | 17,375 | 17,391 | 1,000× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,375 | 17,391 | 1,000× |
| Picco RSS prima del consolidamento | MiB | 17,234 | 17,250 | 0,999× |
| Incremento del picco RSS | MiB | 0,125 | 0,141 | 1,125× |

### 1.000.000 righe × 8 colonne, 4 gruppi con UPDATE e 32 righe aggiunte

| Indicatore | Unità | GlifiStore prima | GlifiStore dopo | Rapporto appaiato |
| --- | --- | ---: | ---: | ---: |
| Consolidamento durevole | ms | 299,862 | 112,658 | 0,375× |
| File principale prima | MiB | 161,969 | 161,969 | 1,000× |
| File principale dopo | MiB | 228,844 | 162,484 | 0,710× |
| Pagine aggiunte al file principale | pagine | 4.280 | 33 | 0,008× |
| Versioni di riga conservate | righe | 0 | 1.000.000 | — |
| Gruppi da riscrivere | gruppi | 5 | 5 | 1,000× |
| Gruppi precedenti riutilizzabili | gruppi | 554 | 554 | 1,000× |
| Gruppi con stessi PageRef | gruppi | 0 | 554 | — |
| Scritture attribuite dal sistema | MiB | 268,574 | 1,594 | 0,006× |
| Letture attribuite dal sistema | MiB | 0,000 | 0,000 | — |
| CPU | ms | 267,708 | 100,371 | 0,384× |
| RSS corrente dopo consolidamento | MiB | 17,344 | 17,391 | 1,000× |
| Picco RSS fino alla fine del consolidamento | MiB | 17,344 | 17,391 | 1,000× |
| Picco RSS prima del consolidamento | MiB | 17,188 | 17,250 | 1,000× |
| Incremento del picco RSS | MiB | 0,141 | 0,141 | 1,000× |

Il profilo resta delimitato alle identità dense, ai BIGINT nonnullable, alla geometria compatibile dei gruppi e all'owner verificato. Altri tipi SQL, identità frammentate, consolidamento incrementale a più segmenti e politiche adattive in background restano aperti.

