# Campagna nativa comparativa

Host **Mac16,3**, 10 processori logici, 16 GiB di RAM. macOS, 27.3, 26C62. Apple clang version 21.0.0 (clang-2100.5.3.3). Build **Release**.

Revisione di base del checkout `fce64eb7ba4523cd34c449bf822648e84b7565f8`. Manifesto dei sorgenti effettivi `6fd89696d2a8e706c59dd9ea2cb71380261957d16efb8247d9d0d5b13c220a07`.

Osservazioni accettate **213/213**; respinte **0**. Profili comparabili completi **25/25**.

[Tabella completa con mediane e intervalli osservati tra processi](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/summary.csv) · [Dati grezzi](https://github.com/gipidevdor/GlifiStore/blob/93773cc7d82d485f4101a90e3c3742e0a5db51c7/engineering/evidence/native-v3-comprehensive-indicators-2026-12-20/raw.jsonl.gz) · [Ambiente e piano](environment.json) · [Esito campagna](outcome.json)

## Interpretazione degli indicatori

- Le tabelle mostrano mediane per profilo delle osservazioni indipendenti accettate. Le colonne dei rapporti esprimono il valore V3 diviso il valore del riferimento. Latenze inferiori e throughput superiori sono favorevoli; le risorse e i rapporti di occupazione richiedono il confronto delle condizioni del carico.
- La frequenza di servizio divide il numero dei campioni per la somma delle rispettive durate. Nel carico concorrente la frequenza effettiva di completamento usa il tempo wall dei partecipanti e tiene quindi conto dell'esecuzione simultanea.
- Nel carico misto le frequenze con checkpoint finale incluso sono derivate nel rapporto dai grezzi per processo, dividendo le scritture completate o la somma di letture e scritture completate per il tempo wall più il checkpoint finale e calcolando poi la mediana delle repliche. Il carico offre un insieme finito di tentativi; le frequenze riguardano i completamenti effettivi. Un mix offerto in regime stazionario con durata e proporzioni fissate richiede un esperimento separato.
- P50, P95 e P99 sono mediane tra processi delle statistiche dei singoli carichi. Per P95 e P99 si usa il rango più prossimo superiore con almeno 20 e 100 campioni per processo, rispettivamente. I campioni sono descrittivi del disegno di prova; una singola osservazione indipendente non stima la variabilità tra processi.
- Il profilo delta e quello consolidato applicano gli stessi oracoli del riferimento; il consolidamento ha una fase misurata separata. Il throughput completo include questa fase quando prevista, il checkpoint del riferimento e il commit nativo.
- La telemetria di scala e dataset partizionati copre l'intero ciclo del carico. La telemetria seriale CRUD, analitica e TEXT e quella concorrente riguarda la fase operativa dopo preparazione separata; nel recupero comprende esclusivamente il processo padre in riapertura. I valori di picco RSS riguardano il processo fino al campionamento; l'occupazione CPU può superare 100% con più partecipanti.
- I byte letti e scritti e le operazioni di blocco sono contatori di risorse attribuiti al processo dal sistema operativo (proxy, distinti dal traffico fisico e dagli IOPS del dispositivo). Il rapporto tra byte attribuiti in scrittura e dimensione finale del file è un indicatore normalizzato, distinto dall'amplificazione fisica delle scritture. L'energia e la potenza medie sono attribuzioni native del processo; `n.d.` indica telemetria o metrica indisponibile.
- Per scala e dataset partizionati il rapporto normalizzato sul payload logico usa al denominatore otto byte per cella SQL BIGINT nella scala e i byte TEXT verificati nei dataset partizionati. Il numeratore è il traffico di scrittura attribuito al processo durante l'intera osservazione. CPU ed energia per riga logica e, per i dataset partizionati, energia per GiB logico, sono derivate dai grezzi della stessa intera osservazione. I rapporti sono calcolati per replica e poi medianati. L'amplificazione fisica delle scritture richiede un protocollo a livello dispositivo.
- La preparazione concorrente, il checkpoint finale e la riapertura dopo interruzione sono fasi esplicite. La prova applica la perdita del processo con cache gestita dal sistema operativo; la perdita di alimentazione e la cache fisica fredda richiedono protocolli distinti.
- I carichi SQL sono comuni, verificati e limitati alle funzioni ammesse. Il confronto include operazioni OLTP e analitiche proprie della campagna; punteggi ufficiali standardizzati richiedono specifiche e protocolli di certificazione ulteriori. BLOB non fa parte del sottoinsieme comune misurato. Il dataset sopra RAM è attestato soltanto quando il payload logico completamente verificato supera la capacità fisica indicata dal piano e dal risultato.

## Sintesi dei risultati comparabili

| Profilo | Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---|---:|---:|---:|---:|---:|
| Scala e persistenza · 1.000.000 righe × 30 colonne | Righe durevoli | righe/s | 256.304,4 | 255.327,2 | 300.918,7 | 0,852× | 0,848× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Righe, tutte le fasi previste | righe/s | 256.304,4 | 167.456,0 | 300.918,7 | 0,852× | 0,556× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Commit e checkpoint | s | 1,047 | 1,064 | 0,111 | 9,425× | 9,574× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | COUNT(*) · prima chiamata | ms | 0,116 | 0,122 | 24,370 | 0,005× | 0,005× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Intervallo ordinato di 128 righe · prima chiamata | µs | 198,541 | 646,667 | 177,208 | 1,120× | 3,649× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Picco RSS | MiB | 13,562 | 14,297 | 11,906 | 1,139× | 1,201× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | File principale | MiB | 354,984 | 743,922 | 89,723 | 3,956× | 8,291× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Scrittura attribuita per byte di payload logico SQL | × | 5,897 | 12,240 | 0,881 | 6,692× | 13,889× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | CPU totale per riga logica del carico | ns/riga | 4.221,15 | 6.040,63 | 5.106,52 | 0,827× | 1,183× |
| Scala e persistenza · 1.000.000 righe × 30 colonne | Energia attribuita per riga logica del carico | nJ/riga | 5.486,74 | 7.365,64 | 6.692,22 | 0,820× | 1,101× |
| Client concorrenti, sole letture · 10.000 righe, 4 partecipanti, 256 tentativi per client | Operazioni completate (totale) | op/s | 28.726,12 | 16.901,90 | 423.811,76 | 0,068× | 0,040× |
| Client concorrenti, sole letture · 10.000 righe, 4 partecipanti, 256 tentativi per client | Lettura completata · P99 | µs | 38,500 | 63,834 | 30,542 | 1,261× | 2,090× |
| Client concorrenti, sole letture · 10.000 righe, 8 partecipanti, 256 tentativi per client | Operazioni completate (totale) | op/s | 28.515,82 | 16.912,14 | 302.557,65 | 0,094× | 0,056× |
| Client concorrenti, sole letture · 10.000 righe, 8 partecipanti, 256 tentativi per client | Lettura completata · P99 | µs | 44,084 | 63,292 | 111,584 | 0,395× | 0,567× |
| Client concorrenti, letture e scritture · 10.000 righe, 4 partecipanti, 32 tentativi per client | Scritture completate, checkpoint finale incluso | op/s | 62,55 | 61,92 | 248,88 | 0,251× | 0,249× |
| Client concorrenti, letture e scritture · 10.000 righe, 4 partecipanti, 32 tentativi per client | Operazioni completate, checkpoint finale incluso | op/s | 250,20 | 247,70 | 995,52 | 0,251× | 0,249× |
| Client concorrenti, letture e scritture · 10.000 righe, 8 partecipanti, 32 tentativi per client | Scritture completate, checkpoint finale incluso | op/s | 61,75 | 61,11 | 250,12 | 0,247× | 0,244× |
| Client concorrenti, letture e scritture · 10.000 righe, 8 partecipanti, 32 tentativi per client | Operazioni completate, checkpoint finale incluso | op/s | 493,98 | 488,88 | 2.000,92 | 0,247× | 0,244× |
| Recupero dopo perdita del processo · 10.000 righe | Durata totale del recupero nel processo padre | ms | 7,457 | 7,328 | 9,636 | 0,774× | 0,760× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | Lettura logica con aperture e verifica | GiB/s | 0,205 | 0,186 | 1,055 | 0,194× | 0,176× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | Picco RSS del processo a fine telemetria | MiB | 55,984 | 82,234 | 46,578 | 1,202× | 1,766× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | File principale | GiB | 21,366 | 42,666 | 17,071 | 1,252× | 2,499× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | Scrittura attribuita per byte di payload logico SQL | × | 5,769 | 10,533 | 2,035 | 2,835× | 5,176× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | CPU totale per riga logica del carico | ns/riga | 667.393,19 | 1.192.404,89 | 710.976,76 | 0,939× | 1,677× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | Energia attribuita per riga logica del carico | nJ/riga | 554.059,21 | 964.336,36 | 880.721,54 | 0,629× | 1,095× |
| Dataset partizionati di grandi dimensioni · 17 GiB di payload logico (sopra la RAM fisica) | Energia attribuita per GiB di payload logico | J/GiB | 4,539 | 7,900 | 7,215 | 0,629× | 1,095× |

## Copertura osservata

| Profilo | Dimensione e carico | Delta | Consolidato | Riferimento | Stato |
|---|---|---:|---:|---:|---|
| Scala e persistenza | 1.000 righe × 3 colonne | 3/3 | 3/3 | 3/3 | Completo |
| Scala e persistenza | 10.000 righe × 3 colonne | 3/3 | 3/3 | 3/3 | Completo |
| Scala e persistenza | 10.000 righe × 30 colonne | 3/3 | 3/3 | 3/3 | Completo |
| Scala e persistenza | 100.000 righe × 30 colonne | 3/3 | 3/3 | 3/3 | Completo |
| Scala e persistenza | 1.000.000 righe × 30 colonne | 3/3 | 3/3 | 3/3 | Completo |
| Operazioni CRUD durevoli | 1.000 righe, 100 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Operazioni CRUD durevoli | 10.000 righe, 20 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Operazioni CRUD durevoli | 100.000 righe, 3 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Interrogazioni analitiche | 1.000 righe, 20 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Interrogazioni analitiche | 10.000 righe, 8 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Interrogazioni analitiche | 100.000 righe, 3 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Valori TEXT e accessi per chiave | 1.000 righe, 100 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Valori TEXT e accessi per chiave | 10.000 righe, 20 ripetizioni per operazione | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, sole letture | 10.000 righe, 1 partecipanti, 256 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, sole letture | 10.000 righe, 2 partecipanti, 256 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, sole letture | 10.000 righe, 4 partecipanti, 256 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, sole letture | 10.000 righe, 8 partecipanti, 256 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, letture e scritture | 10.000 righe, 2 partecipanti, 32 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, letture e scritture | 10.000 righe, 4 partecipanti, 32 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, letture e scritture | 10.000 righe, 8 partecipanti, 32 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Client concorrenti, letture e scritture | 1.000 righe, 2 partecipanti, 128 tentativi per client | 3/3 | 3/3 | 3/3 | Completo |
| Recupero dopo perdita del processo | 1.000 righe | 3/3 | 3/3 | 3/3 | Completo |
| Recupero dopo perdita del processo | 10.000 righe | 3/3 | 3/3 | 3/3 | Completo |
| Dataset partizionati di grandi dimensioni | 32 MiB di payload logico (entro la RAM fisica) | 1/1 | 1/1 | 1/1 | Completo (1 osservazione per motore) |
| Dataset partizionati di grandi dimensioni | 17 GiB di payload logico (sopra la RAM fisica) | 1/1 | 1/1 | 1/1 | Completo (1 osservazione per motore) |

## Scala e persistenza

### 1.000 righe × 3 colonne

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | n.d. | n.d. | 3,156 | — | — |
| Commit e checkpoint | ms | 15,276 | 16,234 | 7,602 | 2,009× | 2,135× |
| Commit | ms | 15,276 | 16,234 | 4,445 | 3,436× | 3,652× |
| Caricamento con tutte le fasi previste | ms | 16,057 | 34,078 | 8,108 | 1,980× | 4,203× |
| Righe, tutte le fasi previste | righe/s | 62.279,3 | 29.344,8 | 123.336,9 | 0,505× | 0,238× |
| Consolidamento | ms | n.d. | 18,045 | n.d. | — | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 330.578,51 | 330.578,51 | 258.064,52 | 1,281× | 1,281× |
| Caricamento durevole | ms | 16,057 | 16,984 | 8,108 | 1,980× | 2,095× |
| Righe durevoli | righe/s | 62.279,3 | 58.880,0 | 123.336,9 | 0,505× | 0,477× |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 48.820,50 | 47.468,50 | 52.980,13 | 0,921× | 0,896× |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 306.128,70 | 294.100,35 | 28.382,32 | 10,786× | 10,362× |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 202.708,18 | 204.089,96 | 7.474,76 | 27,119× | 27,304× |
| Caricamento SQL | µs | 795,625 | 806,375 | 511,208 | 1,556× | 1,577× |
| Righe caricate | righe/s | 1.256.873,5 | 1.240.117,8 | 1.956.150,9 | 0,643× | 0,634× |
| Apertura e DDL | ms | 24,959 | 21,363 | 9,832 | 2,539× | 2,173× |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 555.555,56 | 416.631,95 | 215.044,51 | 2,583× | 1,937× |
| Riapertura | ms | 4,049 | 3,009 | 0,676 | 5,987× | 4,450× |
| Transazione con rollback | µs | 35,750 | 36,833 | 14,166 | 2,524× | 2,600× |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 82.703,41 | 86.206,90 | 34.032,82 | 2,430× | 2,533× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| COUNT(*) · prima chiamata | µs | 70,416 | 65,791 | 14,875 | 4,734× | 4,423× |
| COUNT(*), ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| COUNT(*), ripetuta · P50 | µs | 1,167 | 1,125 | 3,500 | 0,333× | 0,321× |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 | 0,916 | 3,167 | 0,276× | 0,289× |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,375 | 8,458 | 5,292 | 1,583× | 1,598× |
| Equi-JOIN · prima chiamata | µs | 69,500 | 67,458 | 36,833 | 1,887× | 1,831× |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Equi-JOIN, ripetuta · P50 | µs | 18 | 18,084 | 18,041 | 0,998× | 1,002× |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,667 | 14,958 | 16,333 | 0,837× | 0,916× |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 33,500 | 34 | 23,042 | 1,454× | 1,476× |
| SUM filtrata · prima chiamata | µs | 128,666 | 150,292 | 44,208 | 2,910× | 3,400× |
| SUM filtrata, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| SUM filtrata, ripetuta · P50 | µs | 2 | 1,792 | 34,875 | 0,057× | 0,051× |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,584 | 1,583 | 34,250 | 0,046× | 0,046× |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,917 | 9,917 | 36,750 | 0,215× | 0,270× |
| GROUP BY COUNT · prima chiamata | µs | 206,667 | 231,375 | 159,625 | 1,295× | 1,449× |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| GROUP BY COUNT, ripetuta · P50 | µs | 3,167 | 3,333 | 131,125 | 0,024× | 0,025× |
| GROUP BY COUNT, ripetuta · minimo dei campioni | µs | 2,750 | 2,625 | 130,709 | 0,021× | 0,020× |
| GROUP BY COUNT, ripetuta · massimo dei campioni | µs | 12,458 | 11,709 | 141,959 | 0,088× | 0,082× |
| Ricerca puntuale · prima chiamata | µs | 54,542 | 80,917 | 8,583 | 6,355× | 9,428× |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Ricerca puntuale, ripetuta · P50 | µs | 1,250 | 1,291 | 4,500 | 0,278× | 0,287× |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,084 | 1,167 | 4,250 | 0,255× | 0,275× |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 4,209 | 4,916 | 5,584 | 0,754× | 0,880× |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 70,667 | 108 | 33,667 | 2,099× | 3,208× |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 10,625 | 10,875 | 29,500 | 0,360× | 0,369× |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,625 | 9,084 | 25,417 | 0,339× | 0,357× |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 17,417 | 18,875 | 33,042 | 0,527× | 0,571× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | KiB | 352 | 656 | 20 | 17,600× | 32,800× |
| Picco RSS, checkpoint | MiB | n.d. | n.d. | 6,641 | — | — |
| Picco RSS, commit | MiB | 7,422 | 7,422 | 6,641 | 1,118× | 1,118× |
| Picco RSS, consolidamento | MiB | n.d. | 7,812 | n.d. | — | — |
| Picco RSS, caricamento sql | MiB | 6,906 | 6,922 | 6,641 | 1,040× | 1,042× |
| File principale | KiB | 352 | 656 | 20 | 17,600× | 32,800× |
| File principale per riga | B/riga | 360,45 | 671,74 | 20,48 | 17,600× | 32,800× |
| Picco RSS, apertura e ddl | MiB | 6,406 | 6,406 | 6,516 | 0,983× | 0,983× |
| Picco RSS | MiB | 8,297 | 8,703 | 6,891 | 1,204× | 1,263× |
| Picco RSS, riapertura | MiB | 8,281 | 8,703 | 6,891 | 1,202× | 1,263× |
| Picco RSS, transazione con rollback | MiB | 8,266 | 8,688 | 6,844 | 1,208× | 1,269× |
| RSS corrente | MiB | 8,297 | 8,703 | 6,875 | 1,207× | 1,266× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,216 | 2,274 | 7,200 | 0,308× | 0,316× |
| Scrittura attribuita per byte di payload logico SQL | × | 33,280 | 63,659 | 6,144 | 5,417× | 10,361× |
| Potenza media attribuita | W | 0,2173 | 0,1972 | 0,5170 | 0,420× | 0,381× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 46 | 70 | 22 | 2,091× | 3,182× |
| CPU totale per riga logica del carico | ns/riga | 5.073 | 7.354 | 4.693 | 1,081× | 1,567× |
| CPU di sistema | ms | 3,407 | 4,929 | 2,363 | 1,442× | 2,086× |
| CPU totale | ms | 5,073 | 7,354 | 4,693 | 1,081× | 1,567× |
| CPU utente | ms | 1,695 | 2,439 | 2,330 | 0,727× | 1,047× |
| Occupazione CPU del processo | % | 11,16 | 11,70 | 23,66 | 0,472× | 0,494× |
| RSS corrente a fine telemetria | MiB | 8,297 | 8,703 | 6,859 | 1,210× | 1,269× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 0,762 | 1,457 | 0,141 | 5,417× | 10,361× |
| Velocità di scrittura attribuita | MiB/s | 16,505 | 23,752 | 6,969 | 2,368× | 3,408× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 10,151 | 12,539 | 10,198 | 0,995× | 1,230× |
| Energia attribuita per riga logica del carico | nJ/riga | 10.150,70 | 12.539,43 | 10.197,63 | 0,995× | 1,230× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 186 | 212 | 100 | 1,860× | 2,120× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 8,297 | 8,703 | 6,891 | 1,204× | 1,263× |
| Intervallo wall della telemetria | ms | 46,152 | 61,345 | 20,180 | 2,287× | 3,040× |

### 10.000 righe × 3 colonne

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | n.d. | n.d. | 4,205 | — | — |
| Commit e checkpoint | ms | 18,442 | 21,424 | 10,542 | 1,749× | 2,032× |
| Commit | ms | 18,442 | 21,424 | 6,184 | 2,982× | 3,465× |
| Caricamento con tutte le fasi previste | ms | 21,271 | 49,248 | 15,196 | 1,400× | 3,241× |
| Righe, tutte le fasi previste | righe/s | 470.114,4 | 203.054,8 | 658.089,6 | 0,714× | 0,309× |
| Consolidamento | ms | n.d. | 24,998 | n.d. | — | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 318.268,62 | 353.982,30 | 215.452,23 | 1,477× | 1,643× |
| Caricamento durevole | ms | 21,271 | 24,271 | 15,196 | 1,400× | 1,597× |
| Righe durevoli | righe/s | 470.114,4 | 412.013,6 | 658.089,6 | 0,714× | 0,626× |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 54.669,90 | 53.571,62 | 55.710,31 | 0,981× | 0,962× |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 280.379,07 | 273.343,54 | 3.342,34 | 83,887× | 81,782× |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 200.000 | 216.609,63 | 782,12 | 255,717× | 276,953× |
| Caricamento SQL | ms | 2,829 | 2,847 | 4,803 | 0,589× | 0,593× |
| Righe caricate | righe/s | 3.534.869,2 | 3.513.034,4 | 2.081.905,5 | 1,698× | 1,687× |
| Apertura e DDL | ms | 23,362 | 24,380 | 9,352 | 2,498× | 2,607× |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 373.859,73 | 380.952,38 | 224.295,71 | 1,667× | 1,698× |
| Riapertura | ms | 4,418 | 3,278 | 0,649 | 6,804× | 5,048× |
| Transazione con rollback | µs | 34,333 | 40,625 | 30,791 | 1,115× | 1,319× |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 88.364,20 | 86.144,52 | 34.256,20 | 2,580× | 2,515× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| COUNT(*) · prima chiamata | µs | 67,250 | 67 | 16,291 | 4,128× | 4,113× |
| COUNT(*), ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| COUNT(*), ripetuta · P50 | µs | 1,250 | 1,209 | 4,333 | 0,288× | 0,279× |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,917 | 0,875 | 4,042 | 0,227× | 0,216× |
| COUNT(*), ripetuta · massimo dei campioni | µs | 8,417 | 8,125 | 5,958 | 1,413× | 1,364× |
| Equi-JOIN · prima chiamata | µs | 55,708 | 69,167 | 39,209 | 1,421× | 1,764× |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Equi-JOIN, ripetuta · P50 | µs | 15,500 | 17,250 | 17,250 | 0,899× | 1× |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,750 | 12,958 | 15,417 | 0,827× | 0,841× |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 31,750 | 29,625 | 22,916 | 1,385× | 1,293× |
| SUM filtrata · prima chiamata | ms | 0,873 | 1,078 | 0,313 | 2,787× | 3,443× |
| SUM filtrata, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| SUM filtrata, ripetuta · P50 | µs | 3,667 | 1,792 | 298,542 | 0,012× | 0,006× |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,666 | 1,500 | 297,584 | 0,006× | 0,005× |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 6,792 | 9 | 303,167 | 0,022× | 0,030× |
| GROUP BY COUNT · prima chiamata | ms | 1,710 | 1,853 | 1,353 | 1,264× | 1,369× |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,004 | 0,003 | 1,280 | 0,003× | 0,003× |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 | 0,003 | 1,274 | 0,002× | 0,002× |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,010 | 0,008 | 1,285 | 0,008× | 0,007× |
| Ricerca puntuale · prima chiamata | µs | 47,334 | 84,375 | 8,667 | 5,461× | 9,735× |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Ricerca puntuale, ripetuta · P50 | µs | 1,208 | 1,250 | 4,208 | 0,287× | 0,297× |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,083 | 1,125 | 3,917 | 0,276× | 0,287× |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,542 | 4,792 | 5,375 | 1,217× | 0,892× |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 64,042 | 104,334 | 35,875 | 1,785× | 2,908× |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 9,334 | 9,459 | 27,666 | 0,337× | 0,342× |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 8,291 | 8,583 | 25,750 | 0,322× | 0,333× |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 19,334 | 18,791 | 32,875 | 0,588× | 0,572× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,406 | 3,094 | 0,121 | 11,613× | 25,548× |
| Picco RSS, checkpoint | MiB | n.d. | n.d. | 6,766 | — | — |
| Picco RSS, commit | MiB | 9,156 | 9,203 | 6,766 | 1,353× | 1,360× |
| Picco RSS, consolidamento | MiB | n.d. | 11,125 | n.d. | — | — |
| Picco RSS, caricamento sql | MiB | 7 | 7,016 | 6,766 | 1,035× | 1,037× |
| File principale | MiB | 1,406 | 3,094 | 0,121 | 11,613× | 25,548× |
| File principale per riga | B/riga | 147,46 | 324,40 | 12,70 | 11,613× | 25,548× |
| Picco RSS, apertura e ddl | MiB | 6,406 | 6,406 | 6,516 | 0,983× | 0,983× |
| Picco RSS | MiB | 10,016 | 12,016 | 7,344 | 1,364× | 1,636× |
| Picco RSS, riapertura | MiB | 10,016 | 12,016 | 7,266 | 1,378× | 1,654× |
| Picco RSS, transazione con rollback | MiB | 10 | 12 | 7,266 | 1,376× | 1,652× |
| RSS corrente | MiB | 10,016 | 12,016 | 7,344 | 1,364× | 1,636× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,372 | 2,347 | 2,839 | 0,836× | 0,827× |
| Scrittura attribuita per byte di payload logico SQL | × | 14,575 | 31,727 | 1,502 | 9,705× | 21,125× |
| Potenza media attribuita | W | 0,3777 | 0,3752 | 0,8110 | 0,466× | 0,463× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 49 | 71 | 24 | 2,042× | 2,958× |
| CPU totale per riga logica del carico | ns/riga | 1.240,80 | 2.106,20 | 1.790,90 | 0,693× | 1,176× |
| CPU di sistema | ms | 5,030 | 8,380 | 2,828 | 1,779× | 2,963× |
| CPU totale | ms | 12,408 | 21,062 | 17,909 | 0,693× | 1,176× |
| CPU utente | ms | 7,397 | 12,682 | 15,081 | 0,490× | 0,841× |
| Occupazione CPU del processo | % | 23,29 | 25,76 | 50,61 | 0,460× | 0,509× |
| RSS corrente a fine telemetria | MiB | 10,016 | 12,016 | 7,328 | 1,367× | 1,640× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 3,336 | 7,262 | 0,344 | 9,705× | 21,125× |
| Velocità di scrittura attribuita | MiB/s | 63,381 | 89,470 | 9,732 | 6,513× | 9,194× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 19,878 | 30,349 | 28,717 | 0,692× | 1,057× |
| Energia attribuita per riga logica del carico | nJ/riga | 1.987,84 | 3.034,91 | 2.871,72 | 0,692× | 1,057× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 296 | 424 | 130 | 2,277× | 3,262× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 10,016 | 12,016 | 7,344 | 1,364× | 1,636× |
| Intervallo wall della telemetria | ms | 52,633 | 81,163 | 35,323 | 1,490× | 2,298× |

### 10.000 righe × 30 colonne

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | n.d. | n.d. | 9,980 | — | — |
| Commit e checkpoint | ms | 27,764 | 26,156 | 16,393 | 1,694× | 1,596× |
| Commit | ms | 27,764 | 26,156 | 6,413 | 4,329× | 4,079× |
| Caricamento con tutte le fasi previste | ms | 57,763 | 95,733 | 46,040 | 1,255× | 2,079× |
| Righe, tutte le fasi previste | righe/s | 173.121,1 | 104.457,1 | 217.204,2 | 0,797× | 0,481× |
| Consolidamento | ms | n.d. | 38,028 | n.d. | — | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 563.380,28 | 571.428,57 | 77.721,82 | 7,249× | 7,352× |
| Caricamento durevole | ms | 57,763 | 55,782 | 46,040 | 1,255× | 1,212× |
| Righe durevoli | righe/s | 173.121,1 | 179.267,8 | 217.204,2 | 0,797× | 0,825× |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 57.307,25 | 60.060,06 | 50.847,63 | 1,127× | 1,181× |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 304.562,34 | 314.109,81 | 3.141,44 | 96,950× | 99,989× |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 254.790,05 | 258.625,15 | 769,14 | 331,265× | 336,251× |
| Caricamento SQL | ms | 30,007 | 29,670 | 29,865 | 1,005× | 0,993× |
| Righe caricate | righe/s | 333.259,7 | 337.038,4 | 334.835,4 | 0,995× | 1,007× |
| Apertura e DDL | ms | 24,632 | 25,169 | 9,943 | 2,477× | 2,531× |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 306.109,95 | 342.841,47 | 44.859,95 | 6,824× | 7,642× |
| Riapertura | ms | 4,596 | 4,898 | 0,743 | 6,188× | 6,594× |
| Transazione con rollback | µs | 49,542 | 49,667 | 20,458 | 2,422× | 2,428× |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.466,93 | 25.968,50 | 7.122,07 | 3,716× | 3,646× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| COUNT(*) · prima chiamata | µs | 86,834 | 97,125 | 29,125 | 2,981× | 3,335× |
| COUNT(*), ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| COUNT(*), ripetuta · P50 | µs | 0,916 | 0,917 | 12,833 | 0,071× | 0,071× |
| COUNT(*), ripetuta · minimo dei campioni | µs | 0,875 | 0,834 | 11,750 | 0,074× | 0,071× |
| COUNT(*), ripetuta · massimo dei campioni | µs | 4,959 | 4,666 | 14,208 | 0,349× | 0,328× |
| Equi-JOIN · prima chiamata | µs | 67,625 | 66,625 | 39,167 | 1,727× | 1,701× |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Equi-JOIN, ripetuta · P50 | µs | 15,291 | 14,875 | 20,625 | 0,741× | 0,721× |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 12,709 | 13,083 | 16,375 | 0,776× | 0,799× |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 26,292 | 24,459 | 21,583 | 1,218× | 1,133× |
| SUM filtrata · prima chiamata | ms | 1,469 | 1,037 | 0,329 | 4,465× | 3,151× |
| SUM filtrata, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| SUM filtrata, ripetuta · P50 | µs | 1,667 | 1,625 | 318,042 | 0,005× | 0,005× |
| SUM filtrata, ripetuta · minimo dei campioni | µs | 1,416 | 1,417 | 317,041 | 0,004× | 0,004× |
| SUM filtrata, ripetuta · massimo dei campioni | µs | 7,708 | 9,459 | 320,209 | 0,024× | 0,030× |
| GROUP BY COUNT · prima chiamata | ms | 2,283 | 1,802 | 1,357 | 1,682× | 1,327× |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 | 0,003 | 1,299 | 0,002× | 0,002× |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 | 0,003 | 1,284 | 0,002× | 0,002× |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,008 | 0,008 | 1,311 | 0,006× | 0,006× |
| Ricerca puntuale · prima chiamata | µs | 56,750 | 240 | 31,833 | 1,783× | 7,539× |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Ricerca puntuale, ripetuta · P50 | µs | 2,542 | 2,125 | 22,250 | 0,114× | 0,096× |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 1,959 | 1,958 | 18,542 | 0,106× | 0,106× |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 5,833 | 5,625 | 27,417 | 0,213× | 0,205× |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 174,875 | 447,750 | 171,875 | 1,017× | 2,605× |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,958 | 34,583 | 140,667 | 0,241× | 0,246× |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,709 | 31,625 | 131,583 | 0,241× | 0,240× |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 55,417 | 57,458 | 148,667 | 0,373× | 0,386× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 3,781 | 8 | 0,895 | 4,227× | 8,943× |
| Picco RSS, checkpoint | MiB | n.d. | n.d. | 7,984 | — | — |
| Picco RSS, commit | MiB | 16,641 | 16,672 | 7,984 | 2,084× | 2,088× |
| Picco RSS, consolidamento | MiB | n.d. | 17,266 | n.d. | — | — |
| Picco RSS, caricamento sql | MiB | 7,484 | 7,500 | 7,984 | 0,937× | 0,939× |
| File principale | MiB | 3,781 | 8 | 0,895 | 4,227× | 8,943× |
| File principale per riga | B/riga | 396,49 | 838,86 | 93,80 | 4,227× | 8,943× |
| Picco RSS, apertura e ddl | MiB | 6,438 | 6,438 | 6,531 | 0,986× | 0,986× |
| Picco RSS | MiB | 17,781 | 18,844 | 8,781 | 2,025× | 2,146× |
| Picco RSS, riapertura | MiB | 17,781 | 18,844 | 8,688 | 2,047× | 2,169× |
| Picco RSS, transazione con rollback | MiB | 17,781 | 18,828 | 8,672 | 2,050× | 2,171× |
| RSS corrente | MiB | 17,781 | 18,844 | 8,781 | 2,025× | 2,146× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,753 | 3,243 | 2,118 | 1,300× | 1,531× |
| Scrittura attribuita per byte di payload logico SQL | × | 4,548 | 11,334 | 0,828 | 5,495× | 13,693× |
| Potenza media attribuita | W | 0,6898 | 0,6413 | 0,9907 | 0,696× | 0,647× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 53 | 94 | 31 | 1,710× | 3,032× |
| CPU totale per riga logica del carico | ns/riga | 4.520,30 | 6.227,50 | 4.799,50 | 0,942× | 1,298× |
| CPU di sistema | ms | 10,041 | 18,843 | 6,754 | 1,487× | 2,790× |
| CPU totale | ms | 45,203 | 62,275 | 47,995 | 0,942× | 1,298× |
| CPU utente | ms | 35,133 | 43,432 | 41,439 | 0,848× | 1,048× |
| Occupazione CPU del processo | % | 49,48 | 48,59 | 70,47 | 0,702× | 0,690× |
| RSS corrente a fine telemetria | MiB | 17,781 | 18,844 | 8,766 | 2,029× | 2,150× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 10,410 | 25,941 | 1,895 | 5,495× | 13,693× |
| Velocità di scrittura attribuita | MiB/s | 113,012 | 197,783 | 27,816 | 4,063× | 7,110× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 63,541 | 83,208 | 67,677 | 0,939× | 1,230× |
| Energia attribuita per riga logica del carico | nJ/riga | 6.354,13 | 8.320,84 | 6.767,65 | 0,939× | 1,230× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 793 | 861 | 222 | 3,572× | 3,878× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 17,781 | 18,844 | 8,781 | 2,025× | 2,146× |
| Intervallo wall della telemetria | ms | 92,115 | 131,161 | 68,110 | 1,352× | 1,926× |

### 100.000 righe × 30 colonne

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | n.d. | n.d. | 21,169 | — | — |
| Commit e checkpoint | ms | 124,676 | 124,886 | 30,697 | 4,061× | 4,068× |
| Commit | ms | 124,676 | 124,886 | 9,528 | 13,085× | 13,107× |
| Caricamento con tutte le fasi previste | ms | 411,010 | 659,347 | 350,222 | 1,174× | 1,883× |
| Righe, tutte le fasi previste | righe/s | 243.302,8 | 151.665,3 | 285.533,2 | 0,852× | 0,531× |
| Consolidamento | ms | n.d. | 220,755 | n.d. | — | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 552.975,01 | 560.663,83 | 499,71 | 1.106,586× | 1.121,973× |
| Caricamento durevole | ms | 411,010 | 433,802 | 350,222 | 1,174× | 1,239× |
| Righe durevoli | righe/s | 243.302,8 | 230.520,0 | 285.533,2 | 0,852× | 0,807× |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 58.337,61 | 59.494,06 | 53.003,72 | 1,101× | 1,122× |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 113.848,54 | 186.636,80 | 187,62 | 606,799× | 994,752× |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 141.007,92 | 212.765,96 | 50,91 | 2.769,595× | 4.179,025× |
| Caricamento SQL | ms | 286,334 | 290,308 | 319,644 | 0,896× | 0,908× |
| Righe caricate | righe/s | 349.242,1 | 344.461,9 | 312.847,9 | 1,116× | 1,101× |
| Apertura e DDL | ms | 25,530 | 24,157 | 10,013 | 2,550× | 2,413× |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 240.963,86 | 330.556,66 | 45.801,39 | 5,261× | 7,217× |
| Riapertura | ms | 5,342 | 4,895 | 0,802 | 6,661× | 6,104× |
| Transazione con rollback | µs | 64 | 58,375 | 22,125 | 2,893× | 2,638× |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.537,02 | 26.737,97 | 7.159,47 | 3,707× | 3,735× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| COUNT(*) · prima chiamata | ms | 0,125 | 0,114 | 2,527 | 0,049× | 0,045× |
| COUNT(*), ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| COUNT(*), ripetuta · P50 | ms | 0,000959 | 0,000916 | 1,993 | 0,000481× | 0,000460× |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000917 | 0,000833 | 1,924 | 0,000477× | 0,000433× |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,005 | 0,005 | 2,064 | 0,002× | 0,003× |
| Equi-JOIN · prima chiamata | µs | 66,708 | 74,292 | 39,375 | 1,694× | 1,887× |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Equi-JOIN, ripetuta · P50 | µs | 16 | 15,333 | 18,375 | 0,871× | 0,834× |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,208 | 12,917 | 15,375 | 0,859× | 0,840× |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 25,416 | 24,792 | 24,208 | 1,050× | 1,024× |
| SUM filtrata · prima chiamata | ms | 16,093 | 10,845 | 5,342 | 3,012× | 2,030× |
| SUM filtrata, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| SUM filtrata, ripetuta · P50 | ms | 0,002 | 0,002 | 5,335 | 0,000359× | 0,000305× |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 | 0,001 | 5,253 | 0,000278× | 0,000278× |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,029 | 0,020 | 5,425 | 0,005× | 0,004× |
| GROUP BY COUNT · prima chiamata | ms | 15,391 | 10,380 | 19,723 | 0,780× | 0,526× |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 | 0,003 | 19,618 | 0,000144× | 0,000140× |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,003 | 0,002 | 19,458 | 0,000131× | 0,000128× |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,024 | 0,012 | 19,961 | 0,001× | 0,000626× |
| Ricerca puntuale · prima chiamata | µs | 70,416 | 268,166 | 52,875 | 1,332× | 5,072× |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Ricerca puntuale, ripetuta · P50 | µs | 2,500 | 2,125 | 21,958 | 0,114× | 0,097× |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2,083 | 1,958 | 19,209 | 0,108× | 0,102× |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 8,167 | 5,958 | 24,250 | 0,337× | 0,246× |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 194,750 | 425,584 | 171,083 | 1,138× | 2,488× |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,292 | 33,375 | 139,416 | 0,239× | 0,239× |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,667 | 31,750 | 135,459 | 0,234× | 0,234× |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 58,958 | 55 | 143,459 | 0,411× | 0,383× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 35,672 | 74,719 | 8,969 | 3,977× | 8,331× |
| Picco RSS, checkpoint | MiB | n.d. | n.d. | 9,344 | — | — |
| Picco RSS, commit | MiB | 12,281 | 12,266 | 9,344 | 1,314× | 1,313× |
| Picco RSS, consolidamento | MiB | n.d. | 12,562 | n.d. | — | — |
| Picco RSS, caricamento sql | MiB | 7,500 | 7,500 | 9,344 | 0,803× | 0,803× |
| File principale | MiB | 35,672 | 74,719 | 8,969 | 3,977× | 8,331× |
| File principale per riga | B/riga | 374,05 | 783,48 | 94,04 | 3,977× | 8,331× |
| Picco RSS, apertura e ddl | MiB | 6,438 | 6,438 | 6,516 | 0,988× | 0,988× |
| Picco RSS | MiB | 13,422 | 14,156 | 11,672 | 1,150× | 1,213× |
| Picco RSS, riapertura | MiB | 13,422 | 14,156 | 11,672 | 1,150× | 1,213× |
| Picco RSS, transazione con rollback | MiB | 13,406 | 14,156 | 11,672 | 1,149× | 1,213× |
| RSS corrente | MiB | 13,422 | 14,156 | 11,672 | 1,150× | 1,213× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 3,796 | 3,761 | 2,257 | 1,681× | 1,666× |
| Scrittura attribuita per byte di payload logico SQL | × | 5,916 | 12,279 | 0,885 | 6,688× | 13,882× |
| Potenza media attribuita | W | 1,1666 | 1,0465 | 1,2850 | 0,908× | 0,814× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 63 | 284 | 37 | 1,703× | 7,676× |
| CPU totale per riga logica del carico | ns/riga | 4.305,30 | 6.114,96 | 5.083,55 | 0,847× | 1,203× |
| CPU di sistema | ms | 104,049 | 203,905 | 79,335 | 1,312× | 2,570× |
| CPU totale | ms | 430,530 | 611,496 | 508,355 | 0,847× | 1,203× |
| CPU utente | ms | 326,797 | 409,688 | 429,020 | 0,762× | 0,955× |
| Occupazione CPU del processo | % | 90,06 | 87,51 | 96,31 | 0,935× | 0,909× |
| RSS corrente a fine telemetria | MiB | 13,422 | 14,156 | 11,656 | 1,151× | 1,214× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 135,398 | 281,051 | 20,246 | 6,688× | 13,882× |
| Velocità di scrittura attribuita | MiB/s | 283,231 | 394,883 | 38,356 | 7,384× | 10,295× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 557,860 | 746,367 | 678,273 | 0,822× | 1,100× |
| Energia attribuita per riga logica del carico | nJ/riga | 5.578,60 | 7.463,67 | 6.782,73 | 0,822× | 1,100× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 514 | 561 | 407 | 1,263× | 1,378× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 13,422 | 14,156 | 11,672 | 1,150× | 1,213× |
| Intervallo wall della telemetria | ms | 478,050 | 711,732 | 527,844 | 0,906× | 1,348× |

### 1.000.000 righe × 30 colonne

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | n.d. | n.d. | 103,186 | — | — |
| Commit e checkpoint | s | 1,047 | 1,064 | 0,111 | 9,425× | 9,574× |
| Commit | s | 1,047 | 1,064 | 0,009 | 121,978× | 123,906× |
| Caricamento con tutte le fasi previste | s | 3,902 | 5,972 | 3,323 | 1,174× | 1,797× |
| Righe, tutte le fasi previste | righe/s | 256.304,4 | 167.456,0 | 300.918,7 | 0,852× | 0,556× |
| Consolidamento | s | n.d. | 2,055 | n.d. | — | — |
| COUNT(*), ripetuta · frequenza di servizio | op/s | 523.999,16 | 560.789,59 | 42,09 | 12.449,587× | 13.323,683× |
| Caricamento durevole | s | 3,902 | 3,917 | 3,323 | 1,174× | 1,179× |
| Righe durevoli | righe/s | 256.304,4 | 255.327,2 | 300.918,7 | 0,852× | 0,848× |
| Equi-JOIN, ripetuta · frequenza di servizio | op/s | 55.197,39 | 57.306,59 | 52.287,58 | 1,056× | 1,096× |
| SUM filtrata, ripetuta · frequenza di servizio | op/s | 109.390,04 | 117.644,29 | 16,68 | 6.558,083× | 7.052,937× |
| GROUP BY COUNT, ripetuta · frequenza di servizio | op/s | 143.884,89 | 120.120,12 | 4,71 | 30.518,770× | 25.478,132× |
| Caricamento SQL | s | 2,851 | 2,853 | 3,212 | 0,887× | 0,888× |
| Righe caricate | righe/s | 350.774,7 | 350.558,9 | 311.306,7 | 1,127× | 1,126× |
| Apertura e DDL | ms | 25,394 | 26,492 | 11,588 | 2,191× | 2,286× |
| Ricerca puntuale, ripetuta · frequenza di servizio | op/s | 331.455,09 | 253.704,08 | 45.977,01 | 7,209× | 5,518× |
| Riapertura | ms | 5,031 | 4,891 | 0,952 | 5,286× | 5,139× |
| Transazione con rollback | µs | 66,708 | 66,958 | 24 | 2,780× | 2,790× |
| Intervallo ordinato di 128 righe, ripetuta · frequenza di servizio | op/s | 26.408,64 | 25.850,88 | 7.278,02 | 3,629× | 3,552× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| COUNT(*) · prima chiamata | ms | 0,116 | 0,122 | 24,370 | 0,005× | 0,005× |
| COUNT(*), ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| COUNT(*), ripetuta · P50 | ms | 0,000958 | 0,000875 | 23,745 | 0,0000403× | 0,0000368× |
| COUNT(*), ripetuta · minimo dei campioni | ms | 0,000833 | 0,000833 | 23,520 | 0,0000354× | 0,0000354× |
| COUNT(*), ripetuta · massimo dei campioni | ms | 0,006 | 0,005 | 23,961 | 0,000230× | 0,000217× |
| Equi-JOIN · prima chiamata | µs | 68,375 | 73,208 | 39 | 1,753× | 1,877× |
| Equi-JOIN, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Equi-JOIN, ripetuta · P50 | µs | 17,125 | 15,166 | 18,333 | 0,934× | 0,827× |
| Equi-JOIN, ripetuta · minimo dei campioni | µs | 13,041 | 12,833 | 15,709 | 0,830× | 0,817× |
| Equi-JOIN, ripetuta · massimo dei campioni | µs | 27,375 | 25,333 | 25,084 | 1,091× | 1,010× |
| SUM filtrata · prima chiamata | ms | 158,539 | 108,538 | 60,292 | 2,630× | 1,800× |
| SUM filtrata, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| SUM filtrata, ripetuta · P50 | ms | 0,002 | 0,002 | 59,881 | 0,0000271× | 0,0000250× |
| SUM filtrata, ripetuta · minimo dei campioni | ms | 0,001 | 0,001 | 59,741 | 0,0000223× | 0,0000223× |
| SUM filtrata, ripetuta · massimo dei campioni | ms | 0,033 | 0,036 | 60,139 | 0,000543× | 0,000602× |
| GROUP BY COUNT · prima chiamata | ms | 159,105 | 110,441 | 213,217 | 0,746× | 0,518× |
| GROUP BY COUNT, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| GROUP BY COUNT, ripetuta · P50 | ms | 0,003 | 0,003 | 212,112 | 0,0000134× | 0,0000126× |
| GROUP BY COUNT, ripetuta · minimo dei campioni | ms | 0,002 | 0,002 | 209,997 | 0,0000117× | 0,0000119× |
| GROUP BY COUNT, ripetuta · massimo dei campioni | ms | 0,023 | 0,029 | 212,380 | 0,000109× | 0,000136× |
| Ricerca puntuale · prima chiamata | µs | 90,583 | 299,125 | 85,375 | 1,061× | 3,504× |
| Ricerca puntuale, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Ricerca puntuale, ripetuta · P50 | µs | 2,250 | 2,125 | 21,833 | 0,103× | 0,097× |
| Ricerca puntuale, ripetuta · minimo dei campioni | µs | 2 | 1,917 | 18,667 | 0,107× | 0,103× |
| Ricerca puntuale, ripetuta · massimo dei campioni | µs | 6,250 | 7,500 | 24,375 | 0,256× | 0,308× |
| Intervallo ordinato di 128 righe · prima chiamata | µs | 198,541 | 646,667 | 177,208 | 1,120× | 3,649× |
| Intervallo ordinato di 128 righe, ripetuta · numero campioni | unità | 5 | 5 | 5 | — | — |
| Intervallo ordinato di 128 righe, ripetuta · P50 | µs | 33,750 | 34,417 | 137,334 | 0,246× | 0,251× |
| Intervallo ordinato di 128 righe, ripetuta · minimo dei campioni | µs | 31,667 | 31,875 | 133,666 | 0,237× | 0,238× |
| Intervallo ordinato di 128 righe, ripetuta · massimo dei campioni | µs | 54,750 | 59,500 | 141,417 | 0,387× | 0,421× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 368,109 | 752,109 | 96,062 | 3,832× | 7,829× |
| Picco RSS, checkpoint | MiB | n.d. | n.d. | 9,500 | — | — |
| Picco RSS, commit | MiB | 12,422 | 12,344 | 9,500 | 1,308× | 1,299× |
| Picco RSS, consolidamento | MiB | n.d. | 12,672 | n.d. | — | — |
| Picco RSS, caricamento sql | MiB | 7,594 | 7,516 | 9,500 | 0,799× | 0,791× |
| File principale | MiB | 354,984 | 743,922 | 89,723 | 3,956× | 8,291× |
| File principale per riga | B/riga | 372,23 | 780,06 | 94,08 | 3,956× | 8,291× |
| Picco RSS, apertura e ddl | MiB | 6,438 | 6,438 | 6,516 | 0,988× | 0,988× |
| Picco RSS | MiB | 13,562 | 14,297 | 11,906 | 1,139× | 1,201× |
| Picco RSS, riapertura | MiB | 13,562 | 14,297 | 11,906 | 1,139× | 1,201× |
| Picco RSS, transazione con rollback | MiB | 13,531 | 14,297 | 11,906 | 1,136× | 1,201× |
| RSS corrente | MiB | 13,562 | 14,297 | 11,766 | 1,153× | 1,215× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 3,802 | 3,766 | 2,248 | 1,691× | 1,675× |
| Scrittura attribuita per byte di payload logico SQL | × | 5,897 | 12,240 | 0,881 | 6,692× | 13,889× |
| Potenza media attribuita | W | 1,2768 | 1,1758 | 1,3028 | 0,980× | 0,903× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 177 | 1.889 | 89 | 1,989× | 21,225× |
| CPU totale per riga logica del carico | ns/riga | 4.221,15 | 6.040,63 | 5.106,52 | 0,827× | 1,183× |
| CPU di sistema | s | 0,971 | 1,988 | 0,750 | 1,294× | 2,651× |
| CPU totale | s | 4,221 | 6,041 | 5,107 | 0,827× | 1,183× |
| CPU utente | s | 3,250 | 4,052 | 4,357 | 0,746× | 0,930× |
| Occupazione CPU del processo | % | 98,32 | 96,54 | 99,41 | 0,989× | 0,971× |
| RSS corrente a fine telemetria | MiB | 13,562 | 14,297 | 11,750 | 1,154× | 1,217× |
| Byte letti attribuiti dal sistema | KiB | 0 | 220 | 0 | — | — |
| Velocità di lettura attribuita | KiB/s | 0 | 35,040 | 0 | — | — |
| Byte scritti attribuiti dal sistema | GiB | 1,318 | 2,736 | 0,197 | 6,692× | 13,889× |
| Velocità di scrittura attribuita | MiB/s | 313,367 | 446,206 | 38,977 | 8,040× | 11,448× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | J | 5,487 | 7,366 | 6,692 | 0,820× | 1,101× |
| Energia attribuita per riga logica del carico | nJ/riga | 5.486,74 | 7.365,64 | 6.692,22 | 0,820× | 1,101× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 523 | 570 | 426 | 1,228× | 1,338× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 13,562 | 14,297 | 11,906 | 1,139× | 1,201× |
| Intervallo wall della telemetria | s | 4,307 | 6,279 | 5,137 | 0,839× | 1,222× |

## Operazioni CRUD durevoli

### 1.000 righe, 100 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 56,16 | 59,76 | 82,45 | 0,681× | 0,725× |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 522,96 | 553,83 | 48.599,63 | 0,011× | 0,011× |
| DELETE batch · frequenza di servizio | op/s | 50,83 | 53,94 | 82,29 | 0,618× | 0,655× |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 55,93 | 58,95 | 81,24 | 0,688× | 0,726× |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 678,25 | 702,43 | 16.769,50 | 0,040× | 0,042× |
| INSERT batch · frequenza di servizio | op/s | 51,71 | 54,39 | 80,84 | 0,640× | 0,673× |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 55,47 | 56,53 | 82,73 | 0,670× | 0,683× |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 504,12 | 487,30 | 29.036,38 | 0,017× | 0,017× |
| UPDATE batch · frequenza di servizio | op/s | 49,97 | 50,46 | 82,48 | 0,606× | 0,612× |
| Consolidamento | ms | 0 | 18,041 | 0 | — | — |
| Commit in preparazione | ms | 17,864 | 16,192 | 9,565 | 1,868× | 1,693× |
| Caricamento in preparazione | ms | 1,160 | 0,861 | 0,530 | 2,188× | 1,624× |
| Preparazione | ms | 46,335 | 59,016 | 20,308 | 2,282× | 2,906× |
| Apertura e schema in preparazione | ms | 27,230 | 23,986 | 10,268 | 2,652× | 2,336× |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 59,42 | 60,64 | 81,17 | 0,732× | 0,747× |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 564,43 | 566,30 | 83.906,98 | 0,007× | 0,007× |
| DELETE singolo · frequenza di servizio | op/s | 53,76 | 55,04 | 81,08 | 0,663× | 0,679× |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 59,37 | 61,12 | 82,31 | 0,721× | 0,743× |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 688,26 | 746,85 | 69.506,71 | 0,010× | 0,011× |
| INSERT singolo · frequenza di servizio | op/s | 54,65 | 56,50 | 82,20 | 0,665× | 0,687× |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 59,03 | 62,12 | 81,76 | 0,722× | 0,760× |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 705,38 | 750,21 | 55.167,30 | 0,013× | 0,014× |
| UPDATE singolo · frequenza di servizio | op/s | 54,18 | 57,46 | 81,62 | 0,664× | 0,704× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE batch · P50 | ms | 18,872 | 18,715 | 11,959 | 1,578× | 1,565× |
| DELETE batch · P95 | ms | 21,636 | 21,579 | 14,864 | 1,456× | 1,452× |
| DELETE batch · P99 | ms | 22,744 | 22,612 | 16,031 | 1,419× | 1,411× |
| DELETE batch · minimo dei campioni | ms | 17,869 | 14,763 | 11,772 | 1,518× | 1,254× |
| DELETE batch · massimo dei campioni | ms | 27,416 | 25,795 | 18,074 | 1,517× | 1,427× |
| DELETE batch, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE batch, commit e checkpoint · P50 | ms | 17,466 | 16,570 | 11,937 | 1,463× | 1,388× |
| DELETE batch, commit e checkpoint · P95 | ms | 18,891 | 18,728 | 14,838 | 1,273× | 1,262× |
| DELETE batch, commit e checkpoint · P99 | ms | 20,839 | 19,780 | 16,006 | 1,302× | 1,236× |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 16,643 | 13,331 | 11,735 | 1,418× | 1,136× |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 25,830 | 24,373 | 18,066 | 1,430× | 1,349× |
| DELETE batch, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE batch, esecuzione · P50 | ms | 1,522 | 1,466 | 0,021 | 73,290× | 70,595× |
| DELETE batch, esecuzione · P95 | ms | 2,873 | 2,871 | 0,027 | 106,726× | 106,662× |
| DELETE batch, esecuzione · P99 | ms | 2,941 | 2,991 | 0,028 | 103,190× | 104,944× |
| DELETE batch, esecuzione · minimo dei campioni | ms | 1,044 | 1,074 | 0,009 | 119,333× | 122,781× |
| DELETE batch, esecuzione · massimo dei campioni | ms | 2,975 | 3,045 | 0,031 | 95,466× | 97,694× |
| INSERT batch · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT batch · P50 | ms | 18,957 | 18,632 | 11,952 | 1,586× | 1,559× |
| INSERT batch · P95 | ms | 20,852 | 20,834 | 15,929 | 1,309× | 1,308× |
| INSERT batch · P99 | ms | 21,850 | 22,680 | 16,669 | 1,311× | 1,361× |
| INSERT batch · minimo dei campioni | ms | 17,838 | 14,930 | 11,794 | 1,513× | 1,266× |
| INSERT batch · massimo dei campioni | ms | 23,253 | 23,748 | 19,853 | 1,171× | 1,196× |
| INSERT batch, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT batch, commit e checkpoint · P50 | ms | 17,740 | 16,903 | 11,891 | 1,492× | 1,422× |
| INSERT batch, commit e checkpoint · P95 | ms | 18,685 | 19,196 | 15,870 | 1,177× | 1,210× |
| INSERT batch, commit e checkpoint · P99 | ms | 20,221 | 20,118 | 16,591 | 1,219× | 1,213× |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 16,792 | 13,661 | 11,743 | 1,430× | 1,163× |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 20,877 | 22,940 | 19,787 | 1,055× | 1,159× |
| INSERT batch, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT batch, esecuzione · P50 | ms | 1,259 | 1,160 | 0,060 | 20,988× | 19,345× |
| INSERT batch, esecuzione · P95 | ms | 2,266 | 2,259 | 0,076 | 29,864× | 29,777× |
| INSERT batch, esecuzione · P99 | ms | 2,375 | 2,298 | 0,081 | 29,297× | 28,342× |
| INSERT batch, esecuzione · minimo dei campioni | µs | 829,500 | 795,417 | 24,083 | 34,443× | 33,028× |
| INSERT batch, esecuzione · massimo dei campioni | ms | 2,408 | 2,368 | 0,085 | 28,376× | 27,904× |
| UPDATE batch · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE batch · P50 | ms | 19,598 | 19,580 | 11,981 | 1,636× | 1,634× |
| UPDATE batch · P95 | ms | 21,536 | 21,760 | 12,910 | 1,668× | 1,686× |
| UPDATE batch · P99 | ms | 24,597 | 22,357 | 16,074 | 1,530× | 1,391× |
| UPDATE batch · minimo dei campioni | ms | 18,309 | 16,741 | 11,771 | 1,555× | 1,422× |
| UPDATE batch · massimo dei campioni | ms | 28,309 | 25,640 | 18,921 | 1,496× | 1,355× |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE batch, commit e checkpoint · P50 | ms | 17,660 | 17,606 | 11,946 | 1,478× | 1,474× |
| UPDATE batch, commit e checkpoint · P95 | ms | 19,080 | 19,421 | 12,867 | 1,483× | 1,509× |
| UPDATE batch, commit e checkpoint · P99 | ms | 22,577 | 20,627 | 16,042 | 1,407× | 1,286× |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 16,857 | 15,300 | 11,732 | 1,437× | 1,304× |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 25,497 | 23,428 | 18,883 | 1,350× | 1,241× |
| UPDATE batch, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE batch, esecuzione · P50 | ms | 1,659 | 1,961 | 0,033 | 50,115× | 59,231× |
| UPDATE batch, esecuzione · P95 | ms | 2,801 | 2,830 | 0,049 | 56,816× | 57,423× |
| UPDATE batch, esecuzione · P99 | ms | 2,836 | 2,943 | 0,062 | 46,078× | 47,826× |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 0,999 | 1,008 | 0,014 | 73,321× | 73,988× |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 2,987 | 3,069 | 0,065 | 45,920× | 47,187× |
| DELETE singolo · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE singolo · P50 | ms | 18,696 | 17,931 | 11,980 | 1,561× | 1,497× |
| DELETE singolo · P95 | ms | 19,842 | 19,853 | 12,981 | 1,529× | 1,529× |
| DELETE singolo · P99 | ms | 20,106 | 20,843 | 16,993 | 1,183× | 1,227× |
| DELETE singolo · minimo dei campioni | ms | 17,045 | 15,768 | 11,713 | 1,455× | 1,346× |
| DELETE singolo · massimo dei campioni | ms | 26,015 | 26,877 | 23,991 | 1,084× | 1,120× |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,687 | 16,406 | 11,968 | 1,394× | 1,371× |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,468 | 17,476 | 12,970 | 1,347× | 1,347× |
| DELETE singolo, commit e checkpoint · P99 | ms | 18,771 | 18,431 | 16,981 | 1,105× | 1,085× |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 16,124 | 13,470 | 11,701 | 1,378× | 1,151× |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 24,815 | 25,379 | 23,977 | 1,035× | 1,058× |
| DELETE singolo, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| DELETE singolo, esecuzione · P50 | ms | 1,467 | 1,449 | 0,012 | 127,069× | 125,525× |
| DELETE singolo, esecuzione · P95 | ms | 2,502 | 2,478 | 0,016 | 158,825× | 157,328× |
| DELETE singolo, esecuzione · P99 | ms | 2,565 | 2,545 | 0,019 | 133,811× | 132,782× |
| DELETE singolo, esecuzione · minimo dei campioni | µs | 889,667 | 911,333 | 4,583 | 194,123× | 198,851× |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 4,946 | 2,596 | 0,021 | 239,334× | 125,625× |
| INSERT singolo · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT singolo · P50 | ms | 17,961 | 17,823 | 11,954 | 1,503× | 1,491× |
| INSERT singolo · P95 | ms | 19,620 | 18,958 | 12,554 | 1,563× | 1,510× |
| INSERT singolo · P99 | ms | 22,724 | 20,523 | 17,050 | 1,333× | 1,204× |
| INSERT singolo · minimo dei campioni | ms | 16,790 | 14,755 | 11,769 | 1,427× | 1,254× |
| INSERT singolo · massimo dei campioni | ms | 26,652 | 24,913 | 18,766 | 1,420× | 1,328× |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,706 | 16,494 | 11,938 | 1,399× | 1,382× |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,713 | 17,719 | 12,532 | 1,413× | 1,414× |
| INSERT singolo, commit e checkpoint · P99 | ms | 21,363 | 17,965 | 17,034 | 1,254× | 1,055× |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 15,811 | 13,701 | 11,752 | 1,345× | 1,166× |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 25,363 | 23,824 | 18,758 | 1,352× | 1,270× |
| INSERT singolo, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| INSERT singolo, esecuzione · P50 | ms | 1,239 | 1,111 | 0,014 | 89,701× | 80,469× |
| INSERT singolo, esecuzione · P95 | ms | 2,197 | 2,203 | 0,020 | 109,406× | 109,691× |
| INSERT singolo, esecuzione · P99 | ms | 2,285 | 2,276 | 0,022 | 105,646× | 105,233× |
| INSERT singolo, esecuzione · minimo dei campioni | µs | 759,583 | 756,209 | 6,750 | 112,531× | 112,031× |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 2,290 | 2,350 | 0,024 | 94,762× | 97,247× |
| UPDATE singolo · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE singolo · P50 | ms | 17,725 | 17,612 | 11,990 | 1,478× | 1,469× |
| UPDATE singolo · P95 | ms | 19,716 | 19,225 | 13,035 | 1,513× | 1,475× |
| UPDATE singolo · P99 | ms | 23,825 | 22,769 | 15,957 | 1,493× | 1,427× |
| UPDATE singolo · minimo dei campioni | ms | 16,835 | 13,736 | 11,704 | 1,438× | 1,174× |
| UPDATE singolo · massimo dei campioni | ms | 25,764 | 25,398 | 17,153 | 1,502× | 1,481× |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,608 | 16,349 | 11,972 | 1,387× | 1,366× |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,551 | 17,068 | 13,018 | 1,348× | 1,311× |
| UPDATE singolo, commit e checkpoint · P99 | ms | 23,638 | 21,367 | 15,936 | 1,483× | 1,341× |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 16,099 | 12,697 | 11,686 | 1,378× | 1,086× |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 24,111 | 24,006 | 17,142 | 1,407× | 1,400× |
| UPDATE singolo, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE singolo, esecuzione · P50 | ms | 1,206 | 1,201 | 0,017 | 71,441× | 71,158× |
| UPDATE singolo, esecuzione · P95 | ms | 2,364 | 2,374 | 0,027 | 86,374× | 86,709× |
| UPDATE singolo, esecuzione · P99 | ms | 2,466 | 2,492 | 0,032 | 78,187× | 79,003× |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 186,166 | 209,542 | 7,250 | 25,678× | 28,902× |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 2,468 | 2,505 | 0,039 | 63,958× | 64,933× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 112,438 | 112,266 | 0,020 | 5.756,800× | 5.748× |
| File principale | MiB | 100,344 | 100,938 | 0,020 | 5.137,600× | 5.168× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,599 | 2,590 | 600,800 | 0,004× | 0,004× |
| Potenza media attribuita | W | 0,0384 | 0,0455 | 0,0065 | 5,914× | 6,999× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 11.443 | 11.433 | 7.564 | 1,513× | 1,512× |
| CPU di sistema | s | 1,062 | 1,054 | 0,294 | 3,615× | 3,587× |
| CPU totale | s | 1,991 | 1,953 | 0,343 | 5,804× | 5,694× |
| CPU utente | ms | 928,390 | 903,884 | 48,200 | 19,261× | 18,753× |
| Occupazione CPU del processo | % | 17,62 | 17,55 | 4,71 | 3,741× | 3,727× |
| RSS corrente a fine telemetria | MiB | 9,609 | 9,953 | 7,188 | 1,337× | 1,385× |
| Byte letti attribuiti dal sistema | KiB | 4 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 349,332 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 260,770 | 261,402 | 11,734 | 22,223× | 22,277× |
| Velocità di scrittura attribuita | MiB/s | 22,480 | 23,488 | 1,593 | 14,116× | 14,749× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 446,006 | 499,435 | 44,891 | 9,935× | 11,125× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 138 | 107 | 36 | 3,833× | 2,972× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,609 | 9,953 | 7,188 | 1,337× | 1,385× |
| Intervallo wall della telemetria | s | 11,602 | 11,128 | 7,368 | 1,575× | 1,510× |

### 10.000 righe, 20 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 46,15 | 46,12 | 85,78 | 0,538× | 0,538× |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 141,08 | 139,92 | 48.207,06 | 0,003× | 0,003× |
| DELETE batch · frequenza di servizio | op/s | 34,78 | 34,73 | 85,60 | 0,406× | 0,406× |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 46,28 | 46,56 | 85,31 | 0,542× | 0,546× |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 230,81 | 229,41 | 17.180,26 | 0,013× | 0,013× |
| INSERT batch · frequenza di servizio | op/s | 38,55 | 38,70 | 84,88 | 0,454× | 0,456× |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 47,20 | 45,63 | 90,06 | 0,524× | 0,507× |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 140,27 | 140,75 | 27.190,80 | 0,005× | 0,005× |
| UPDATE batch · frequenza di servizio | op/s | 35,36 | 34,46 | 89,70 | 0,394× | 0,384× |
| Consolidamento | ms | 0 | 26,951 | 0 | — | — |
| Commit in preparazione | ms | 22,089 | 21,829 | 9,307 | 2,373× | 2,346× |
| Caricamento in preparazione | ms | 3,325 | 2,887 | 4,789 | 0,694× | 0,603× |
| Preparazione | ms | 51,817 | 81,139 | 25,143 | 2,061× | 3,227× |
| Apertura e schema in preparazione | ms | 26,598 | 28,133 | 11,047 | 2,408× | 2,547× |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 57,70 | 57,11 | 86,65 | 0,666× | 0,659× |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 182,88 | 183,51 | 83.536,26 | 0,002× | 0,002× |
| DELETE singolo · frequenza di servizio | op/s | 43,86 | 43,57 | 86,53 | 0,507× | 0,504× |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 58,77 | 57,61 | 83,59 | 0,703× | 0,689× |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 236,89 | 236,14 | 71.942,96 | 0,003× | 0,003× |
| INSERT singolo · frequenza di servizio | op/s | 47,06 | 46,31 | 83,48 | 0,564× | 0,555× |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 59,36 | 59,13 | 83,94 | 0,707× | 0,704× |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 197,87 | 198,66 | 45.066,26 | 0,004× | 0,004× |
| UPDATE singolo · frequenza di servizio | op/s | 45,66 | 45,51 | 83,78 | 0,545× | 0,543× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE batch · P50 | ms | 28,595 | 28,911 | 11,945 | 2,394× | 2,420× |
| DELETE batch · P95 | ms | 30,000 | 30,058 | 13,240 | 2,266× | 2,270× |
| DELETE batch · minimo dei campioni | ms | 27,034 | 27,047 | 7,964 | 3,394× | 3,396× |
| DELETE batch · massimo dei campioni | ms | 33,087 | 34,096 | 14,234 | 2,325× | 2,395× |
| DELETE batch, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE batch, commit e checkpoint · P50 | ms | 21,362 | 21,604 | 11,917 | 1,793× | 1,813× |
| DELETE batch, commit e checkpoint · P95 | ms | 22,866 | 22,887 | 13,214 | 1,730× | 1,732× |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 19,991 | 19,941 | 7,949 | 2,515× | 2,509× |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 25,983 | 27,046 | 14,208 | 1,829× | 1,904× |
| DELETE batch, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE batch, esecuzione · P50 | ms | 7,130 | 7,106 | 0,021 | 339,517× | 338,396× |
| DELETE batch, esecuzione · P95 | ms | 7,230 | 7,286 | 0,025 | 289,220× | 291,447× |
| DELETE batch, esecuzione · minimo dei campioni | ms | 7,006 | 6,961 | 0,009 | 820,241× | 814,861× |
| DELETE batch, esecuzione · massimo dei campioni | ms | 7,332 | 7,341 | 0,029 | 255,415× | 255,727× |
| INSERT batch · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT batch · P50 | ms | 25,946 | 25,932 | 11,936 | 2,174× | 2,173× |
| INSERT batch · P95 | ms | 26,937 | 26,072 | 16,919 | 1,592× | 1,541× |
| INSERT batch · minimo dei campioni | ms | 24,897 | 23,912 | 7,977 | 3,121× | 2,998× |
| INSERT batch · massimo dei campioni | ms | 26,976 | 26,955 | 17,270 | 1,562× | 1,561× |
| INSERT batch, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT batch, commit e checkpoint · P50 | ms | 21,593 | 21,568 | 11,875 | 1,818× | 1,816× |
| INSERT batch, commit e checkpoint · P95 | ms | 22,615 | 21,715 | 16,874 | 1,340× | 1,287× |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 20,569 | 19,732 | 7,934 | 2,592× | 2,487× |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 22,663 | 22,637 | 17,245 | 1,314× | 1,313× |
| INSERT batch, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT batch, esecuzione · P50 | ms | 4,314 | 4,361 | 0,060 | 71,929× | 72,711× |
| INSERT batch, esecuzione · P95 | ms | 4,414 | 4,447 | 0,074 | 59,381× | 59,822× |
| INSERT batch, esecuzione · minimo dei campioni | ms | 4,198 | 4,211 | 0,024 | 173,122× | 173,648× |
| INSERT batch, esecuzione · massimo dei campioni | ms | 4,474 | 4,492 | 0,076 | 58,713× | 58,943× |
| UPDATE batch · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE batch · P50 | ms | 28,288 | 28,308 | 11,929 | 2,371× | 2,373× |
| UPDATE batch · P95 | ms | 29,308 | 29,290 | 12,064 | 2,429× | 2,428× |
| UPDATE batch · minimo dei campioni | ms | 27,237 | 27,191 | 6,804 | 4,003× | 3,996× |
| UPDATE batch · massimo dei campioni | ms | 29,394 | 36,162 | 13,984 | 2,102× | 2,586× |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE batch, commit e checkpoint · P50 | ms | 21,246 | 21,213 | 11,880 | 1,788× | 1,786× |
| UPDATE batch, commit e checkpoint · P95 | ms | 22,098 | 22,187 | 12,028 | 1,837× | 1,845× |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 20,206 | 20,117 | 6,772 | 2,984× | 2,971× |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 22,279 | 29,096 | 13,951 | 1,597× | 2,086× |
| UPDATE batch, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE batch, esecuzione · P50 | ms | 7,115 | 7,069 | 0,035 | 201,001× | 199,717× |
| UPDATE batch, esecuzione · P95 | ms | 7,393 | 7,257 | 0,046 | 159,566× | 156,631× |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 6,951 | 6,916 | 0,029 | 236,637× | 235,424× |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 7,448 | 7,714 | 0,050 | 148,713× | 154,024× |
| DELETE singolo · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE singolo · P50 | ms | 21,976 | 22,924 | 11,975 | 1,835× | 1,914× |
| DELETE singolo · P95 | ms | 23,902 | 23,937 | 12,629 | 1,893× | 1,895× |
| DELETE singolo · minimo dei campioni | ms | 21,814 | 21,804 | 6,826 | 3,196× | 3,194× |
| DELETE singolo · massimo dei campioni | ms | 36,984 | 27,033 | 15,946 | 2,319× | 1,695× |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE singolo, commit e checkpoint · P50 | ms | 16,622 | 17,482 | 11,961 | 1,390× | 1,462× |
| DELETE singolo, commit e checkpoint · P95 | ms | 17,664 | 18,533 | 12,613 | 1,400× | 1,469× |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 16,400 | 16,393 | 6,814 | 2,407× | 2,406× |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 31,538 | 21,484 | 15,932 | 1,980× | 1,348× |
| DELETE singolo, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| DELETE singolo, esecuzione · P50 | ms | 5,428 | 5,432 | 0,012 | 453,093× | 453,408× |
| DELETE singolo, esecuzione · P95 | ms | 5,654 | 5,584 | 0,016 | 362,835× | 358,330× |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 5,280 | 5,264 | 0,005 | 967,319× | 964,502× |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 6,469 | 5,620 | 0,019 | 348,070× | 302,420× |
| INSERT singolo · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT singolo · P50 | ms | 21,141 | 21,125 | 11,943 | 1,770× | 1,769× |
| INSERT singolo · P95 | ms | 22,143 | 26,973 | 13,307 | 1,664× | 2,027× |
| INSERT singolo · minimo dei campioni | ms | 20,062 | 20,130 | 7,216 | 2,780× | 2,789× |
| INSERT singolo · massimo dei campioni | ms | 22,152 | 27,848 | 13,615 | 1,627× | 2,045× |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT singolo, commit e checkpoint · P50 | ms | 16,935 | 16,916 | 11,920 | 1,421× | 1,419× |
| INSERT singolo, commit e checkpoint · P95 | ms | 17,910 | 22,489 | 13,291 | 1,348× | 1,692× |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 15,862 | 15,941 | 7,205 | 2,201× | 2,212× |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 18,012 | 23,753 | 13,600 | 1,324× | 1,746× |
| INSERT singolo, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| INSERT singolo, esecuzione · P50 | ms | 4,158 | 4,207 | 0,016 | 254,579× | 257,582× |
| INSERT singolo, esecuzione · P95 | ms | 4,264 | 4,394 | 0,022 | 191,302× | 197,109× |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 4,092 | 4,141 | 0,007 | 621,475× | 628,886× |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 5,107 | 4,486 | 0,022 | 228,237× | 200,514× |
| UPDATE singolo · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE singolo · P50 | ms | 22,156 | 22,171 | 11,964 | 1,852× | 1,853× |
| UPDATE singolo · P95 | ms | 22,295 | 23,208 | 15,949 | 1,398× | 1,455× |
| UPDATE singolo · minimo dei campioni | ms | 16,639 | 16,640 | 8,848 | 1,880× | 1,881× |
| UPDATE singolo · massimo dei campioni | ms | 22,458 | 23,392 | 16,136 | 1,392× | 1,450× |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE singolo, commit e checkpoint · P50 | ms | 16,862 | 16,845 | 11,940 | 1,412× | 1,411× |
| UPDATE singolo, commit e checkpoint · P95 | ms | 17,081 | 17,898 | 15,922 | 1,073× | 1,124× |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 14,916 | 16,003 | 8,835 | 1,688× | 1,811× |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 17,209 | 18,028 | 16,112 | 1,068× | 1,119× |
| UPDATE singolo, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE singolo, esecuzione · P50 | ms | 5,296 | 5,269 | 0,020 | 265,062× | 263,724× |
| UPDATE singolo, esecuzione · P95 | ms | 5,438 | 5,383 | 0,048 | 112,803× | 111,671× |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 144,208 | 170,584 | 7,625 | 18,913× | 22,372× |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 5,441 | 5,433 | 0,055 | 98,860× | 98,714× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 96,531 | 96,594 | 0,133 | 726,824× | 727,294× |
| File principale | MiB | 84,844 | 89,281 | 0,133 | 638,824× | 672,235× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,745 | 2,670 | 26,088 | 0,105× | 0,102× |
| Potenza media attribuita | W | 0,4356 | 0,4407 | 0,0059 | 73,986× | 74,860× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 2.604 | 2.637 | 1.545 | 1,685× | 1,707× |
| CPU di sistema | ms | 272,329 | 276,087 | 60,318 | 4,515× | 4,577× |
| CPU totale | s | 1,047 | 1,054 | 0,074 | 14,155× | 14,255× |
| CPU utente | ms | 774,468 | 777,954 | 13,127 | 58,998× | 59,264× |
| Occupazione CPU del processo | % | 33,79 | 33,93 | 5,17 | 6,534× | 6,560× |
| RSS corrente a fine telemetria | MiB | 11,672 | 15,344 | 8,734 | 1,336× | 1,757× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 232,910 | 238,418 | 3,465 | 67,221× | 68,811× |
| Velocità di scrittura attribuita | MiB/s | 75,193 | 76,710 | 2,436 | 30,863× | 31,485× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | J | 1,349 | 1,376 | 0,008 | 161,146× | 164,378× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 160 | 266 | 127 | 1,260× | 2,094× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 11,672 | 15,344 | 8,734 | 1,336× | 1,757× |
| Intervallo wall della telemetria | s | 3,097 | 3,108 | 1,422 | 2,178× | 2,186× |

### 100.000 righe, 3 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch, commit e checkpoint · frequenza di servizio | op/s | 11,07 | 11,08 | 93,12 | 0,119× | 0,119× |
| DELETE batch, esecuzione · frequenza di servizio | op/s | 15,64 | 15,50 | 103.448,28 | 0,000151× | 0,000150× |
| DELETE batch · frequenza di servizio | op/s | 6,48 | 6,46 | 93,01 | 0,070× | 0,069× |
| INSERT batch, commit e checkpoint · frequenza di servizio | op/s | 11,32 | 11,20 | 90,04 | 0,126× | 0,124× |
| INSERT batch, esecuzione · frequenza di servizio | op/s | 27,82 | 27,64 | 33.410,92 | 0,000833× | 0,000827× |
| INSERT batch · frequenza di servizio | op/s | 8,04 | 7,99 | 89,80 | 0,090× | 0,089× |
| UPDATE batch, commit e checkpoint · frequenza di servizio | op/s | 11,45 | 11,37 | 92,20 | 0,124× | 0,123× |
| UPDATE batch, esecuzione · frequenza di servizio | op/s | 15,74 | 15,57 | 29.580,84 | 0,000532× | 0,000527× |
| UPDATE batch · frequenza di servizio | op/s | 6,62 | 6,61 | 91,91 | 0,072× | 0,072× |
| Consolidamento | ms | 0 | 130,690 | 0 | — | — |
| Commit in preparazione | ms | 87,283 | 87,967 | 14,606 | 5,976× | 6,022× |
| Caricamento in preparazione | ms | 20,499 | 20,798 | 48,482 | 0,423× | 0,429× |
| Preparazione | ms | 134,336 | 265,531 | 73,616 | 1,825× | 3,607× |
| Apertura e schema in preparazione | ms | 26,005 | 25,995 | 10,537 | 2,468× | 2,467× |
| DELETE singolo, commit e checkpoint · frequenza di servizio | op/s | 55,22 | 24,18 | 87,60 | 0,630× | 0,276× |
| DELETE singolo, esecuzione · frequenza di servizio | op/s | 21,37 | 20,89 | 102.564,10 | 0,000208× | 0,000204× |
| DELETE singolo · frequenza di servizio | op/s | 15,43 | 11,21 | 87,52 | 0,176× | 0,128× |
| INSERT singolo, commit e checkpoint · frequenza di servizio | op/s | 52,60 | 20,34 | 82,92 | 0,634× | 0,245× |
| INSERT singolo, esecuzione · frequenza di servizio | op/s | 27,94 | 27,41 | 152.858,45 | 0,000183× | 0,000179× |
| INSERT singolo · frequenza di servizio | op/s | 18,19 | 11,61 | 82,87 | 0,219× | 0,140× |
| UPDATE singolo, commit e checkpoint · frequenza di servizio | op/s | 48,78 | 37,44 | 81,48 | 0,599× | 0,460× |
| UPDATE singolo, esecuzione · frequenza di servizio | op/s | 32,02 | 31,78 | 98.765,43 | 0,000324× | 0,000322× |
| UPDATE singolo · frequenza di servizio | op/s | 19,16 | 17,15 | 81,40 | 0,235× | 0,211× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| DELETE batch · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE batch · P50 | ms | 155,765 | 154,817 | 11,991 | 12,990× | 12,911× |
| DELETE batch · minimo dei campioni | ms | 150,344 | 151,693 | 8,264 | 18,192× | 18,355× |
| DELETE batch · massimo dei campioni | ms | 156,743 | 157,727 | 12,004 | 13,058× | 13,140× |
| DELETE batch, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE batch, commit e checkpoint · P50 | ms | 90,038 | 90,590 | 11,983 | 7,514× | 7,560× |
| DELETE batch, commit e checkpoint · minimo dei campioni | ms | 86,706 | 87,708 | 8,245 | 10,516× | 10,638× |
| DELETE batch, commit e checkpoint · massimo dei campioni | ms | 93,532 | 92,340 | 11,996 | 7,797× | 7,697× |
| DELETE batch, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE batch, esecuzione · P50 | ms | 63,703 | 64,226 | 0,008 | 7.761,107× | 7.824,775× |
| DELETE batch, esecuzione · minimo dei campioni | ms | 63,428 | 63,470 | 0,007 | 8.551,745× | 8.557,402× |
| DELETE batch, esecuzione · massimo dei campioni | ms | 64,961 | 65,386 | 0,014 | 4.585,363× | 4.615,371× |
| INSERT batch · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT batch · P50 | ms | 124,154 | 124,967 | 11,945 | 10,394× | 10,462× |
| INSERT batch · minimo dei campioni | ms | 123,883 | 124,857 | 9,472 | 13,079× | 13,181× |
| INSERT batch · massimo dei campioni | ms | 124,918 | 125,826 | 11,992 | 10,417× | 10,493× |
| INSERT batch, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT batch, commit e checkpoint · P50 | ms | 88,018 | 89,028 | 11,919 | 7,384× | 7,469× |
| INSERT batch, commit e checkpoint · minimo dei campioni | ms | 88,005 | 88,173 | 9,430 | 9,332× | 9,350× |
| INSERT batch, commit e checkpoint · massimo dei campioni | ms | 89,078 | 89,905 | 11,970 | 7,442× | 7,511× |
| INSERT batch, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT batch, esecuzione · P50 | ms | 35,865 | 36,007 | 0,026 | 1.390,592× | 1.396,114× |
| INSERT batch, esecuzione · minimo dei campioni | ms | 35,839 | 35,870 | 0,023 | 1.586,903× | 1.588,285× |
| INSERT batch, esecuzione · massimo dei campioni | ms | 36,148 | 36,925 | 0,041 | 880,771× | 899,705× |
| UPDATE batch · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE batch · P50 | ms | 151,501 | 151,194 | 11,973 | 12,654× | 12,628× |
| UPDATE batch · minimo dei campioni | ms | 148,835 | 150,098 | 8,668 | 17,170× | 17,316× |
| UPDATE batch · massimo dei campioni | ms | 153,135 | 152,673 | 12,480 | 12,270× | 12,233× |
| UPDATE batch, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE batch, commit e checkpoint · P50 | ms | 88,061 | 88,111 | 11,944 | 7,373× | 7,377× |
| UPDATE batch, commit e checkpoint · minimo dei campioni | ms | 85,465 | 87,505 | 8,621 | 9,914× | 10,150× |
| UPDATE batch, commit e checkpoint · massimo dei campioni | ms | 88,991 | 88,349 | 12,443 | 7,152× | 7,101× |
| UPDATE batch, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE batch, esecuzione · P50 | ms | 63,657 | 63,607 | 0,039 | 1.646,296× | 1.644,990× |
| UPDATE batch, esecuzione · minimo dei campioni | ms | 62,632 | 63,083 | 0,014 | 4.582,745× | 4.615,747× |
| UPDATE batch, esecuzione · massimo dei campioni | ms | 64,411 | 64,323 | 0,050 | 1.280,746× | 1.278,995× |
| DELETE singolo · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE singolo · P50 | ms | 64,986 | 64,929 | 11,980 | 5,424× | 5,420× |
| DELETE singolo · minimo dei campioni | ms | 63,854 | 64,747 | 10,276 | 6,214× | 6,301× |
| DELETE singolo · massimo dei campioni | ms | 65,935 | 138,060 | 12,006 | 5,492× | 11,499× |
| DELETE singolo, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE singolo, commit e checkpoint · P50 | ms | 18,126 | 18,565 | 11,962 | 1,515× | 1,552× |
| DELETE singolo, commit e checkpoint · minimo dei campioni | ms | 17,842 | 18,166 | 10,269 | 1,737× | 1,769× |
| DELETE singolo, commit e checkpoint · massimo dei campioni | ms | 19,117 | 87,409 | 11,988 | 1,595× | 7,291× |
| DELETE singolo, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| DELETE singolo, esecuzione · P50 | ms | 46,781 | 47,047 | 0,006 | 8.195,705× | 8.242,277× |
| DELETE singolo, esecuzione · minimo dei campioni | ms | 46,698 | 46,347 | 0,004 | 10.987,853× | 10.905,265× |
| DELETE singolo, esecuzione · massimo dei campioni | ms | 46,894 | 50,115 | 0,019 | 2.484,430× | 2.655,115× |
| INSERT singolo · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT singolo · P50 | ms | 55,467 | 55,461 | 11,988 | 4,627× | 4,627× |
| INSERT singolo · minimo dei campioni | ms | 54,313 | 54,103 | 11,943 | 4,548× | 4,530× |
| INSERT singolo · massimo dei campioni | ms | 55,581 | 145,894 | 12,120 | 4,586× | 12,037× |
| INSERT singolo, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT singolo, commit e checkpoint · P50 | ms | 18,690 | 20,088 | 11,982 | 1,560× | 1,677× |
| INSERT singolo, commit e checkpoint · minimo dei campioni | ms | 18,474 | 18,504 | 11,935 | 1,548× | 1,550× |
| INSERT singolo, commit e checkpoint · massimo dei campioni | ms | 19,585 | 107,269 | 12,110 | 1,617× | 8,858× |
| INSERT singolo, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| INSERT singolo, esecuzione · P50 | ms | 35,489 | 35,598 | 0,006 | 5.914,847× | 5.932,972× |
| INSERT singolo, esecuzione · minimo dei campioni | ms | 35,176 | 35,325 | 0,006 | 6.207,113× | 6.233,391× |
| INSERT singolo, esecuzione · massimo dei campioni | ms | 36,819 | 38,624 | 0,007 | 5.020,277× | 5.266,487× |
| UPDATE singolo · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE singolo · P50 | ms | 65,794 | 65,356 | 11,996 | 5,485× | 5,448× |
| UPDATE singolo · minimo dei campioni | ms | 24,381 | 28,611 | 11,980 | 2,035× | 2,388× |
| UPDATE singolo · massimo dei campioni | ms | 66,683 | 73,805 | 12,908 | 5,166× | 5,718× |
| UPDATE singolo, commit e checkpoint · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE singolo, commit e checkpoint · P50 | ms | 20,148 | 25,622 | 11,988 | 1,681× | 2,137× |
| UPDATE singolo, commit e checkpoint · minimo dei campioni | ms | 18,383 | 18,972 | 11,972 | 1,535× | 1,585× |
| UPDATE singolo, commit e checkpoint · massimo dei campioni | ms | 24,219 | 35,528 | 12,892 | 1,879× | 2,756× |
| UPDATE singolo, esecuzione · numero campioni | unità | 3 | 3 | 3 | — | — |
| UPDATE singolo, esecuzione · P50 | ms | 46,751 | 46,804 | 0,008 | 6.065,311× | 6.072,090× |
| UPDATE singolo, esecuzione · minimo dei campioni | µs | 174,625 | 203,791 | 7,458 | 23,414× | 27,325× |
| UPDATE singolo, esecuzione · massimo dei campioni | ms | 46,775 | 47,378 | 0,014 | 3.371,198× | 3.414,649× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 128,359 | 174,562 | 1,195 | 107,386× | 146,039× |
| File principale | MiB | 120,062 | 162,484 | 1,195 | 100,444× | 135,935× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 3,442 | 3,045 | 0,399 | 8,634× | 7,637× |
| Potenza media attribuita | W | 0,9267 | 0,9037 | 0,0386 | 24,020× | 23,425× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 887 | 1.060 | 222 | 3,995× | 4,775× |
| CPU di sistema | ms | 300,575 | 340,584 | 7,342 | 40,939× | 46,388× |
| CPU totale | s | 1,410 | 1,504 | 0,028 | 51,229× | 54,663× |
| CPU utente | s | 1,104 | 1,163 | 0,020 | 54,853× | 57,803× |
| Occupazione CPU del processo | % | 70,92 | 69,19 | 12,21 | 5,810× | 5,669× |
| RSS corrente a fine telemetria | MiB | 25,578 | 25,781 | 23,672 | 1,081× | 1,089× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 413,297 | 494,734 | 0,477 | 867,246× | 1.038,131× |
| Velocità di scrittura attribuita | MiB/s | 207,926 | 224,371 | 2,118 | 98,192× | 105,958× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | J | 1,842 | 1,961 | 0,009 | 211,174× | 224,810× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 882 | 871 | 994 | 0,887× | 0,876× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 25,578 | 25,781 | 23,672 | 1,081× | 1,089× |
| Intervallo wall della telemetria | s | 1,988 | 2,170 | 0,225 | 8,832× | 9,641× |

## Interrogazioni analitiche

### 1.000 righe, 20 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Consolidamento | ms | 0 | 19,966 | 0 | — | — |
| Scansione completa · frequenza di servizio | op/s | 4.215,63 | 3.821,29 | 8.802,99 | 0,479× | 0,434× |
| JOIN e aggregazione · frequenza di servizio | op/s | 83,97 | 83,86 | 5.279,08 | 0,016× | 0,016× |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 3.035,59 | 2.817,15 | 4.502,64 | 0,674× | 0,626× |
| Commit in preparazione | ms | 18,627 | 17,586 | 8,529 | 2,184× | 2,062× |
| Caricamento in preparazione | ms | 1,585 | 1,532 | 0,538 | 2,945× | 2,847× |
| Preparazione | ms | 81,534 | 99,074 | 28,709 | 2,840× | 3,451× |
| Apertura e schema in preparazione | ms | 61,322 | 59,520 | 19,664 | 3,119× | 3,027× |
| JOIN di tre tabelle · frequenza di servizio | op/s | 12.816,06 | 6.571,83 | 47.383,82 | 0,270× | 0,139× |
| Funzione finestra di rango · frequenza di servizio | op/s | 3.003,49 | 2.802,00 | 10.559,18 | 0,284× | 0,265× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scansione completa · numero campioni | unità | 20 | 20 | 20 | — | — |
| Scansione completa · P50 | µs | 232,416 | 256,708 | 111,520 | 2,084× | 2,302× |
| Scansione completa · P95 | µs | 235,291 | 265,834 | 119,125 | 1,975× | 2,232× |
| Scansione completa · minimo dei campioni | µs | 228,125 | 252,375 | 109,333 | 2,087× | 2,308× |
| Scansione completa · massimo dei campioni | µs | 341,083 | 373,708 | 141,500 | 2,410× | 2,641× |
| JOIN e aggregazione · numero campioni | unità | 20 | 20 | 20 | — | — |
| JOIN e aggregazione · P50 | ms | 11,892 | 11,921 | 0,187 | 63,483× | 63,636× |
| JOIN e aggregazione · P95 | ms | 12,087 | 12,022 | 0,195 | 61,934× | 61,599× |
| JOIN e aggregazione · minimo dei campioni | ms | 11,816 | 11,862 | 0,185 | 63,872× | 64,118× |
| JOIN e aggregazione · massimo dei campioni | ms | 12,115 | 12,085 | 0,216 | 56,044× | 55,908× |
| Ordinamento non indicizzato · numero campioni | unità | 20 | 20 | 20 | — | — |
| Ordinamento non indicizzato · P50 | µs | 324,813 | 353,167 | 219,376 | 1,481× | 1,610× |
| Ordinamento non indicizzato · P95 | µs | 345,500 | 369,625 | 228,833 | 1,510× | 1,615× |
| Ordinamento non indicizzato · minimo dei campioni | µs | 316,042 | 341,375 | 217,500 | 1,453× | 1,570× |
| Ordinamento non indicizzato · massimo dei campioni | µs | 368,417 | 394,875 | 259,291 | 1,421× | 1,523× |
| JOIN di tre tabelle · numero campioni | unità | 20 | 20 | 20 | — | — |
| JOIN di tre tabelle · P50 | µs | 71,666 | 143,416 | 18,584 | 3,856× | 7,717× |
| JOIN di tre tabelle · P95 | µs | 104,709 | 186,875 | 27,167 | 3,854× | 6,879× |
| JOIN di tre tabelle · minimo dei campioni | µs | 69,500 | 138,959 | 18,083 | 3,843× | 7,685× |
| JOIN di tre tabelle · massimo dei campioni | µs | 135,958 | 222,958 | 43,292 | 3,140× | 5,150× |
| Funzione finestra di rango · numero campioni | unità | 20 | 20 | 20 | — | — |
| Funzione finestra di rango · P50 | µs | 331,583 | 354,708 | 90,438 | 3,666× | 3,922× |
| Funzione finestra di rango · P95 | µs | 338,208 | 365,917 | 107,875 | 3,135× | 3,392× |
| Funzione finestra di rango · minimo dei campioni | µs | 327,125 | 353,208 | 89,834 | 3,641× | 3,932× |
| Funzione finestra di rango · massimo dei campioni | µs | 354,792 | 369,334 | 136,667 | 2,596× | 2,702× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 0,594 | 1,141 | 0,027 | 21,714× | 41,714× |
| File principale | MiB | 0,594 | 1,141 | 0,027 | 21,714× | 41,714× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 1,842 | 0,959 | 0 | — | — |
| Potenza media attribuita | W | 1,2741 | 1,2723 | 0,9793 | 1,301× | 1,299× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 20 | 20 | 0 | — | — |
| CPU di sistema | ms | 175,986 | 176,697 | 0,241 | 730,232× | 733,183× |
| CPU totale | ms | 258,206 | 261,817 | 13,985 | 18,463× | 18,721× |
| CPU utente | ms | 82,225 | 85,058 | 13,744 | 5,983× | 6,189× |
| Occupazione CPU del processo | % | 99,75 | 99,74 | 100,05 | 0,997× | 0,997× |
| RSS corrente a fine telemetria | MiB | 9,375 | 10,094 | 7,219 | 1,299× | 1,398× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 1,094 | 1,094 | 0 | — | — |
| Velocità di scrittura attribuita | MiB/s | 4,225 | 4,167 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 330,433 | 333,353 | 13,688 | 24,140× | 24,353× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 98 | 97 | 35 | 2,800× | 2,771× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,375 | 10,094 | 7,219 | 1,299× | 1,398× |
| Intervallo wall della telemetria | ms | 258,846 | 262,502 | 13,977 | 18,519× | 18,780× |

### 10.000 righe, 8 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Consolidamento | ms | 0 | 25,089 | 0 | — | — |
| Scansione completa · frequenza di servizio | op/s | 433,27 | 404,90 | 904,42 | 0,479× | 0,448× |
| JOIN e aggregazione · frequenza di servizio | op/s | 6,55 | 6,54 | 534,87 | 0,012× | 0,012× |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 251,90 | 243,30 | 409,03 | 0,616× | 0,595× |
| Commit in preparazione | ms | 20,671 | 21,566 | 8,276 | 2,498× | 2,606× |
| Caricamento in preparazione | ms | 3,662 | 3,697 | 4,799 | 0,763× | 0,770× |
| Preparazione | ms | 78,520 | 105,028 | 32,263 | 2,434× | 3,255× |
| Apertura e schema in preparazione | ms | 54,191 | 53,815 | 19,188 | 2,824× | 2,805× |
| JOIN di tre tabelle · frequenza di servizio | op/s | 11.123,36 | 6.152,86 | 39.751,75 | 0,280× | 0,155× |
| Funzione finestra di rango · frequenza di servizio | op/s | 24,19 | 24,07 | 9.735,83 | 0,002× | 0,002× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scansione completa · numero campioni | unità | 8 | 8 | 8 | — | — |
| Scansione completa · P50 | ms | 2,252 | 2,423 | 1,077 | 2,091× | 2,250× |
| Scansione completa · minimo dei campioni | ms | 2,216 | 2,409 | 1,049 | 2,112× | 2,296× |
| Scansione completa · massimo dei campioni | ms | 2,636 | 2,778 | 1,346 | 1,958× | 2,063× |
| JOIN e aggregazione · numero campioni | unità | 8 | 8 | 8 | — | — |
| JOIN e aggregazione · P50 | ms | 152,463 | 152,811 | 1,851 | 82,359× | 82,546× |
| JOIN e aggregazione · minimo dei campioni | ms | 151,676 | 152,009 | 1,831 | 82,834× | 83,016× |
| JOIN e aggregazione · massimo dei campioni | ms | 154,436 | 153,301 | 1,955 | 79,001× | 78,420× |
| Ordinamento non indicizzato · numero campioni | unità | 8 | 8 | 8 | — | — |
| Ordinamento non indicizzato · P50 | ms | 3,978 | 4,102 | 2,429 | 1,638× | 1,689× |
| Ordinamento non indicizzato · minimo dei campioni | ms | 3,862 | 4,034 | 2,402 | 1,608× | 1,679× |
| Ordinamento non indicizzato · massimo dei campioni | ms | 4,085 | 4,208 | 2,576 | 1,586× | 1,634× |
| JOIN di tre tabelle · numero campioni | unità | 8 | 8 | 8 | — | — |
| JOIN di tre tabelle · P50 | µs | 82,396 | 155,375 | 21,021 | 3,920× | 7,391× |
| JOIN di tre tabelle · minimo dei campioni | µs | 61,333 | 134,375 | 16,833 | 3,644× | 7,983× |
| JOIN di tre tabelle · massimo dei campioni | µs | 146,875 | 224,250 | 44,750 | 3,282× | 5,011× |
| Funzione finestra di rango · numero campioni | unità | 8 | 8 | 8 | — | — |
| Funzione finestra di rango · P50 | ms | 41,274 | 41,566 | 0,097 | 425,505× | 428,509× |
| Funzione finestra di rango · minimo dei campioni | ms | 41,060 | 41,233 | 0,092 | 444,494× | 446,370× |
| Funzione finestra di rango · massimo dei campioni | ms | 41,811 | 41,880 | 0,136 | 306,775× | 307,281× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,656 | 3,594 | 0,129 | 12,848× | 27,879× |
| File principale | MiB | 1,656 | 3,594 | 0,129 | 12,848× | 27,879× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 6,887 | 3,174 | 0 | — | — |
| Potenza media attribuita | W | 1,2928 | 1,2934 | 1,1373 | 1,137× | 1,137× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 51 | 51 | 0 | — | — |
| CPU di sistema | s | 1,175 | 1,179 | 0,000525 | 2.237,501× | 2.246,543× |
| CPU totale | s | 1,602 | 1,607 | 0,049 | 32,478× | 32,564× |
| CPU utente | ms | 426,411 | 431,475 | 48,768 | 8,744× | 8,848× |
| Occupazione CPU del processo | % | 99,62 | 99,67 | 100,02 | 0,996× | 0,996× |
| RSS corrente a fine telemetria | MiB | 12,109 | 14,438 | 9,422 | 1,285× | 1,532× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 11,406 | 11,406 | 0 | — | — |
| Velocità di scrittura attribuita | MiB/s | 7,091 | 7,071 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | J | 2,076 | 2,086 | 0,056 | 37,006× | 37,177× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 162 | 162 | 168 | 0,964× | 0,964× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 12,109 | 14,438 | 9,422 | 1,285× | 1,532× |
| Intervallo wall della telemetria | s | 1,609 | 1,613 | 0,049 | 32,609× | 32,700× |

### 100.000 righe, 3 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Consolidamento | ms | 0 | 108,731 | 0 | — | — |
| Scansione completa · frequenza di servizio | op/s | 41,27 | 38,55 | 88,23 | 0,468× | 0,437× |
| JOIN e aggregazione · frequenza di servizio | op/s | 0,65 | 0,65 | 42,02 | 0,015× | 0,015× |
| Ordinamento non indicizzato · frequenza di servizio | op/s | 0,23 | 0,23 | 29,49 | 0,008× | 0,008× |
| Commit in preparazione | ms | 65,078 | 65,085 | 12,785 | 5,090× | 5,091× |
| Caricamento in preparazione | ms | 22,157 | 22,330 | 49,128 | 0,451× | 0,455× |
| Preparazione | ms | 141,913 | 249,195 | 78,641 | 1,805× | 3,169× |
| Apertura e schema in preparazione | ms | 54,733 | 53,961 | 17,132 | 3,195× | 3,150× |
| JOIN di tre tabelle · frequenza di servizio | op/s | 5.209,84 | 3.593,36 | 24.699,90 | 0,211× | 0,145× |
| Funzione finestra di rango · frequenza di servizio | op/s | 2,62 | 2,60 | 7.951,42 | 0,000330× | 0,000327× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scansione completa · numero campioni | unità | 3 | 3 | 3 | — | — |
| Scansione completa · P50 | ms | 24,732 | 26,371 | 10,676 | 2,317× | 2,470× |
| Scansione completa · minimo dei campioni | ms | 22,707 | 24,554 | 10,648 | 2,133× | 2,306× |
| Scansione completa · massimo dei campioni | ms | 25,487 | 26,947 | 12,491 | 2,040× | 2,157× |
| JOIN e aggregazione · numero campioni | unità | 3 | 3 | 3 | — | — |
| JOIN e aggregazione · P50 | s | 1,546 | 1,544 | 0,024 | 65,002× | 64,913× |
| JOIN e aggregazione · minimo dei campioni | s | 1,532 | 1,543 | 0,024 | 64,800× | 65,271× |
| JOIN e aggregazione · massimo dei campioni | s | 1,550 | 1,552 | 0,024 | 64,481× | 64,592× |
| Ordinamento non indicizzato · numero campioni | unità | 3 | 3 | 3 | — | — |
| Ordinamento non indicizzato · P50 | s | 4,394 | 4,404 | 0,034 | 129,457× | 129,727× |
| Ordinamento non indicizzato · minimo dei campioni | s | 4,376 | 4,364 | 0,034 | 130,521× | 130,167× |
| Ordinamento non indicizzato · massimo dei campioni | s | 4,420 | 4,407 | 0,034 | 128,207× | 127,833× |
| JOIN di tre tabelle · numero campioni | unità | 3 | 3 | 3 | — | — |
| JOIN di tre tabelle · P50 | µs | 176,375 | 270,458 | 36,417 | 4,843× | 7,427× |
| JOIN di tre tabelle · minimo dei campioni | µs | 158,208 | 250,625 | 32,625 | 4,849× | 7,682× |
| JOIN di tre tabelle · massimo dei campioni | µs | 233 | 317,208 | 51,875 | 4,492× | 6,115× |
| Funzione finestra di rango · numero campioni | unità | 3 | 3 | 3 | — | — |
| Funzione finestra di rango · P50 | ms | 382,061 | 386,987 | 0,126 | 3.042,302× | 3.081,522× |
| Funzione finestra di rango · minimo dei campioni | ms | 380,506 | 379,050 | 0,108 | 3.508,327× | 3.494,905× |
| Funzione finestra di rango · massimo dei campioni | ms | 384,087 | 387,231 | 0,143 | 2.681,238× | 2.703,180× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 12,266 | 27,891 | 1,199 | 10,228× | 23,257× |
| File principale | MiB | 12,266 | 27,891 | 1,199 | 10,228× | 23,257× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 4,748 | 2,108 | 3,987 | 1,191× | 0,529× |
| Potenza media attribuita | W | 1,2061 | 1,2066 | 1,3771 | 0,876× | 0,876× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 180 | 107 | 7 | 25,714× | 15,286× |
| CPU di sistema | s | 13,107 | 13,079 | 0,013 | 1.021,859× | 1.019,682× |
| CPU totale | s | 19,068 | 19,053 | 0,234 | 81,634× | 81,571× |
| CPU utente | s | 5,960 | 5,974 | 0,221 | 27,000× | 27,064× |
| Occupazione CPU del processo | % | 99,87 | 99,88 | 99,32 | 1,006× | 1,006× |
| RSS corrente a fine telemetria | MiB | 37,562 | 38,078 | 26,562 | 1,414× | 1,434× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 58,242 | 58,789 | 4,781 | 12,181× | 12,296× |
| Velocità di scrittura attribuita | MiB/s | 3,044 | 3,082 | 20,325 | 0,150× | 0,152× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | J | 22,977 | 23,032 | 0,324 | 70,930× | 71,100× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 1.654 | 1.654 | 1.177 | 1,405× | 1,405× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 37,562 | 38,078 | 26,562 | 1,414× | 1,434× |
| Intervallo wall della telemetria | s | 19,091 | 19,074 | 0,235 | 81,157× | 81,086× |

## Valori TEXT e accessi per chiave

### 1.000 righe, 100 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Consolidamento | ms | 0 | 18,380 | 0 | — | — |
| Commit in preparazione | ms | 16,702 | 16,872 | 9,608 | 1,738× | 1,756× |
| Caricamento in preparazione | ms | 2,235 | 2,256 | 1,285 | 1,739× | 1,756× |
| Preparazione | ms | 43,060 | 61,185 | 20,754 | 2,075× | 2,948× |
| Apertura e schema in preparazione | ms | 23,883 | 23,671 | 9,729 | 2,455× | 2,433× |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 3.236,72 | 3.252,53 | 16.826,51 | 0,192× | 0,193× |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 2.657,72 | 2.669,41 | 8.688,79 | 0,306× | 0,307× |
| Chiave TEXT presente · frequenza di servizio | op/s | 28.618,12 | 28.659,51 | 164.372,57 | 0,174× | 0,174× |
| Chiave TEXT assente · frequenza di servizio | op/s | 62.079,72 | 63.207,61 | 230.370,69 | 0,269× | 0,274× |
| Intervallo TEXT · frequenza di servizio | op/s | 3.036,72 | 3.034,25 | 61.157,59 | 0,050× | 0,050× |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 64,03 | 62,97 | 83,42 | 0,768× | 0,755× |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 368,76 | 369,55 | 51.139,91 | 0,007× | 0,007× |
| UPDATE TEXT · frequenza di servizio | op/s | 54,08 | 53,81 | 83,27 | 0,650× | 0,646× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 100 | 100 | 100 | — | — |
| Uguaglianza TEXT non indicizzata · P50 | µs | 301,250 | 302,125 | 58,729 | 5,129× | 5,144× |
| Uguaglianza TEXT non indicizzata · P95 | µs | 351,333 | 366,166 | 66,292 | 5,300× | 5,524× |
| Uguaglianza TEXT non indicizzata · P99 | µs | 419,500 | 415 | 71,083 | 5,902× | 5,838× |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | µs | 299,083 | 296,750 | 54,042 | 5,534× | 5,491× |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | µs | 433,125 | 426,792 | 96,167 | 4,504× | 4,438× |
| LIKE TEXT non indicizzato · numero campioni | unità | 100 | 100 | 100 | — | — |
| LIKE TEXT non indicizzato · P50 | µs | 368,333 | 369,541 | 113,375 | 3,249× | 3,259× |
| LIKE TEXT non indicizzato · P95 | µs | 430,084 | 429,042 | 123,542 | 3,481× | 3,473× |
| LIKE TEXT non indicizzato · P99 | µs | 465,292 | 510,708 | 139,666 | 3,331× | 3,657× |
| LIKE TEXT non indicizzato · minimo dei campioni | µs | 366,125 | 364 | 110 | 3,328× | 3,309× |
| LIKE TEXT non indicizzato · massimo dei campioni | µs | 543,791 | 543,166 | 164,916 | 3,297× | 3,294× |
| Chiave TEXT presente · numero campioni | unità | 100 | 100 | 100 | — | — |
| Chiave TEXT presente · P50 | µs | 32,458 | 32,375 | 5,750 | 5,645× | 5,630× |
| Chiave TEXT presente · P95 | µs | 38,333 | 38,667 | 7 | 5,476× | 5,524× |
| Chiave TEXT presente · P99 | µs | 56,542 | 55,791 | 10,791 | 5,240× | 5,170× |
| Chiave TEXT presente · minimo dei campioni | µs | 32,041 | 32,042 | 5,375 | 5,961× | 5,961× |
| Chiave TEXT presente · massimo dei campioni | µs | 159,291 | 151,583 | 26 | 6,127× | 5,830× |
| Chiave TEXT assente · numero campioni | unità | 100 | 100 | 100 | — | — |
| Chiave TEXT assente · P50 | µs | 11,084 | 11,166 | 4,250 | 2,608× | 2,627× |
| Chiave TEXT assente · P95 | µs | 13,166 | 13,834 | 4,583 | 2,873× | 3,019× |
| Chiave TEXT assente · P99 | µs | 17,917 | 17,084 | 5,541 | 3,234× | 3,083× |
| Chiave TEXT assente · minimo dei campioni | µs | 10,875 | 10,917 | 4,083 | 2,663× | 2,674× |
| Chiave TEXT assente · massimo dei campioni | µs | 494,250 | 442,791 | 8,541 | 57,868× | 51,843× |
| Intervallo TEXT · numero campioni | unità | 100 | 100 | 100 | — | — |
| Intervallo TEXT · P50 | µs | 319,500 | 321,292 | 15,958 | 20,021× | 20,133× |
| Intervallo TEXT · P95 | µs | 374,875 | 385,375 | 18,250 | 20,541× | 21,116× |
| Intervallo TEXT · P99 | µs | 418,250 | 478,625 | 24,584 | 17,013× | 19,469× |
| Intervallo TEXT · minimo dei campioni | µs | 315,833 | 315,166 | 15,125 | 20,882× | 20,837× |
| Intervallo TEXT · massimo dei campioni | µs | 445,833 | 498,209 | 31,084 | 14,343× | 16,028× |
| UPDATE TEXT · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE TEXT · P50 | ms | 18,675 | 18,833 | 11,962 | 1,561× | 1,574× |
| UPDATE TEXT · P95 | ms | 21,647 | 21,788 | 12,039 | 1,798× | 1,810× |
| UPDATE TEXT · P99 | ms | 21,797 | 22,002 | 15,042 | 1,449× | 1,463× |
| UPDATE TEXT · minimo dei campioni | ms | 14,881 | 15,872 | 10,850 | 1,372× | 1,463× |
| UPDATE TEXT · massimo dei campioni | ms | 21,814 | 25,698 | 19,018 | 1,147× | 1,351× |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 15,656 | 15,930 | 11,943 | 1,311× | 1,334× |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,908 | 16,991 | 12,018 | 1,407× | 1,414× |
| UPDATE TEXT, commit e checkpoint · P99 | ms | 17,244 | 17,383 | 15,021 | 1,148× | 1,157× |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 12,557 | 13,769 | 10,830 | 1,159× | 1,271× |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 17,272 | 22,668 | 18,994 | 0,909× | 1,193× |
| UPDATE TEXT, esecuzione · numero campioni | unità | 100 | 100 | 100 | — | — |
| UPDATE TEXT, esecuzione · P50 | ms | 2,443 | 2,477 | 0,019 | 127,030× | 128,789× |
| UPDATE TEXT, esecuzione · P95 | ms | 4,695 | 4,716 | 0,030 | 155,852× | 156,550× |
| UPDATE TEXT, esecuzione · P99 | ms | 5,144 | 5,176 | 0,038 | 134,199× | 135,020× |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 1,396 | 1,410 | 0,006 | 251,887× | 254,542× |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 5,215 | 5,268 | 0,046 | 112,753× | 113,898× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 9,891 | 10,516 | 0,266 | 37,235× | 39,588× |
| File principale | MiB | 9,859 | 10,484 | 0,207 | 47,623× | 50,642× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 4,160 | 3,963 | 14,113 | 0,295× | 0,281× |
| Potenza media attribuita | W | 0,1298 | 0,1318 | 0,0331 | 3,927× | 3,987× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 1.840 | 1.840 | 1.234 | 1,491× | 1,491× |
| CPU di sistema | ms | 186,014 | 185,130 | 53,837 | 3,455× | 3,439× |
| CPU totale | ms | 481,148 | 478,710 | 87,099 | 5,524× | 5,496× |
| CPU utente | ms | 295,134 | 291,266 | 33,359 | 8,847× | 8,731× |
| Occupazione CPU del processo | % | 24,31 | 23,86 | 7,09 | 3,426× | 3,363× |
| RSS corrente a fine telemetria | MiB | 9,719 | 10,578 | 7,891 | 1,232× | 1,341× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 41,016 | 41,551 | 2,922 | 14,037× | 14,221× |
| Velocità di scrittura attribuita | MiB/s | 20,722 | 20,958 | 2,372 | 8,736× | 8,835× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 252,110 | 259,939 | 40,794 | 6,180× | 6,372× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 80 | 112 | 42 | 1,905× | 2,667× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,719 | 10,578 | 7,891 | 1,232× | 1,341× |
| Intervallo wall della telemetria | s | 1,979 | 1,983 | 1,232 | 1,607× | 1,609× |

### 10.000 righe, 20 ripetizioni per operazione

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Consolidamento | ms | 0 | 37,912 | 0 | — | — |
| Commit in preparazione | ms | 28,145 | 28,396 | 15,545 | 1,811× | 1,827× |
| Caricamento in preparazione | ms | 12,575 | 12,172 | 11,502 | 1,093× | 1,058× |
| Preparazione | ms | 64,728 | 103,378 | 36,659 | 1,766× | 2,820× |
| Apertura e schema in preparazione | ms | 25,016 | 24,824 | 9,086 | 2,753× | 2,732× |
| Uguaglianza TEXT non indicizzata · frequenza di servizio | op/s | 345,37 | 339,39 | 1.975,79 | 0,175× | 0,172× |
| LIKE TEXT non indicizzato · frequenza di servizio | op/s | 284,97 | 282,15 | 1.017,63 | 0,280× | 0,277× |
| Chiave TEXT presente · frequenza di servizio | op/s | 25.167,68 | 25.195,55 | 111.239,65 | 0,226× | 0,226× |
| Chiave TEXT assente · frequenza di servizio | op/s | 5.600,21 | 5.574,59 | 203.479,50 | 0,028× | 0,027× |
| Intervallo TEXT · frequenza di servizio | op/s | 333,79 | 329,57 | 53.505,55 | 0,006× | 0,006× |
| UPDATE TEXT, commit e checkpoint · frequenza di servizio | op/s | 62,22 | 60,75 | 82,94 | 0,750× | 0,732× |
| UPDATE TEXT, esecuzione · frequenza di servizio | op/s | 92,85 | 92,72 | 101.887,98 | 0,000911× | 0,000910× |
| UPDATE TEXT · frequenza di servizio | op/s | 37,49 | 36,68 | 82,87 | 0,452× | 0,443× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Uguaglianza TEXT non indicizzata · numero campioni | unità | 20 | 20 | 20 | — | — |
| Uguaglianza TEXT non indicizzata · P50 | ms | 2,890 | 2,947 | 0,507 | 5,700× | 5,812× |
| Uguaglianza TEXT non indicizzata · P95 | ms | 2,920 | 2,966 | 0,527 | 5,542× | 5,629× |
| Uguaglianza TEXT non indicizzata · minimo dei campioni | ms | 2,876 | 2,923 | 0,453 | 6,343× | 6,447× |
| Uguaglianza TEXT non indicizzata · massimo dei campioni | ms | 2,931 | 2,988 | 0,613 | 4,777× | 4,872× |
| LIKE TEXT non indicizzato · numero campioni | unità | 20 | 20 | 20 | — | — |
| LIKE TEXT non indicizzato · P50 | ms | 3,510 | 3,522 | 0,976 | 3,596× | 3,608× |
| LIKE TEXT non indicizzato · P95 | ms | 3,569 | 3,579 | 1,007 | 3,543× | 3,553× |
| LIKE TEXT non indicizzato · minimo dei campioni | ms | 3,452 | 3,494 | 0,958 | 3,603× | 3,647× |
| LIKE TEXT non indicizzato · massimo dei campioni | ms | 3,638 | 3,698 | 1,097 | 3,316× | 3,371× |
| Chiave TEXT presente · numero campioni | unità | 20 | 20 | 20 | — | — |
| Chiave TEXT presente · P50 | µs | 35,459 | 35,771 | 7,270 | 4,877× | 4,920× |
| Chiave TEXT presente · P95 | µs | 41,541 | 42 | 11,250 | 3,693× | 3,733× |
| Chiave TEXT presente · minimo dei campioni | µs | 29,167 | 29,417 | 6,833 | 4,269× | 4,305× |
| Chiave TEXT presente · massimo dei campioni | µs | 126,750 | 118,500 | 31,917 | 3,971× | 3,713× |
| Chiave TEXT assente · numero campioni | unità | 20 | 20 | 20 | — | — |
| Chiave TEXT assente · P50 | µs | 12,771 | 12,896 | 4,541 | 2,812× | 2,840× |
| Chiave TEXT assente · P95 | µs | 14,750 | 14,875 | 5,750 | 2,565× | 2,587× |
| Chiave TEXT assente · minimo dei campioni | µs | 12,542 | 12,708 | 4,375 | 2,867× | 2,905× |
| Chiave TEXT assente · massimo dei campioni | ms | 3,327 | 3,339 | 0,009 | 380,210× | 381,614× |
| Intervallo TEXT · numero campioni | unità | 20 | 20 | 20 | — | — |
| Intervallo TEXT · P50 | ms | 2,996 | 3,028 | 0,018 | 167,029× | 168,785× |
| Intervallo TEXT · P95 | ms | 3,038 | 3,084 | 0,021 | 145,232× | 147,445× |
| Intervallo TEXT · minimo dei campioni | ms | 2,956 | 3,003 | 0,017 | 178,247× | 181,109× |
| Intervallo TEXT · massimo dei campioni | ms | 3,108 | 3,116 | 0,033 | 95,372× | 95,622× |
| UPDATE TEXT · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE TEXT · P50 | ms | 26,914 | 26,884 | 11,989 | 2,245× | 2,242× |
| UPDATE TEXT · P95 | ms | 26,995 | 27,038 | 12,711 | 2,124× | 2,127× |
| UPDATE TEXT · minimo dei campioni | ms | 25,885 | 25,879 | 11,709 | 2,211× | 2,210× |
| UPDATE TEXT · massimo dei campioni | ms | 27,620 | 39,701 | 12,994 | 2,126× | 3,055× |
| UPDATE TEXT, commit e checkpoint · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE TEXT, commit e checkpoint · P50 | ms | 16,035 | 16,075 | 11,982 | 1,338× | 1,342× |
| UPDATE TEXT, commit e checkpoint · P95 | ms | 16,439 | 16,349 | 12,698 | 1,295× | 1,288× |
| UPDATE TEXT, commit e checkpoint · minimo dei campioni | ms | 14,948 | 14,878 | 11,696 | 1,278× | 1,272× |
| UPDATE TEXT, commit e checkpoint · massimo dei campioni | ms | 16,980 | 28,961 | 12,987 | 1,308× | 2,230× |
| UPDATE TEXT, esecuzione · numero campioni | unità | 20 | 20 | 20 | — | — |
| UPDATE TEXT, esecuzione · P50 | ms | 10,798 | 10,788 | 0,007 | 1.485,078× | 1.483,714× |
| UPDATE TEXT, esecuzione · P95 | ms | 10,925 | 10,948 | 0,018 | 618,396× | 619,745× |
| UPDATE TEXT, esecuzione · minimo dei campioni | ms | 10,530 | 10,520 | 0,006 | 1.831,232× | 1.829,478× |
| UPDATE TEXT, esecuzione · massimo dei campioni | ms | 10,966 | 11,025 | 0,024 | 459,297× | 461,761× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 4,781 | 10,250 | 1,926 | 2,483× | 5,323× |
| File principale | MiB | 4,781 | 10,250 | 1,926 | 2,483× | 5,323× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 8,529 | 4,504 | 0,284 | 30,036× | 15,860× |
| Potenza media attribuita | W | 0,7480 | 0,7612 | 0,2001 | 3,738× | 3,804× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 426 | 428 | 244 | 1,746× | 1,754× |
| CPU di sistema | ms | 70,442 | 72,618 | 6,542 | 10,768× | 11,100× |
| CPU totale | ms | 435,998 | 450,793 | 55,159 | 7,904× | 8,173× |
| CPU utente | ms | 365,615 | 378,175 | 48,601 | 7,523× | 7,781× |
| Occupazione CPU del processo | % | 58,49 | 59,70 | 18,85 | 3,103× | 3,168× |
| RSS corrente a fine telemetria | MiB | 15,984 | 16,156 | 12,828 | 1,246× | 1,259× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 40,781 | 46,164 | 0,547 | 74,571× | 84,414× |
| Velocità di scrittura attribuita | MiB/s | 54,910 | 60,950 | 1,857 | 29,567× | 32,819× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 555,974 | 571,180 | 57,813 | 9,617× | 9,880× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 216 | 204 | 222 | 0,973× | 0,919× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 15,984 | 16,156 | 12,828 | 1,246× | 1,259× |
| Intervallo wall della telemetria | ms | 742,698 | 757,403 | 294,469 | 2,522× | 2,572× |

## Client concorrenti, sole letture

### 10.000 righe, 1 partecipanti, 256 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | µs | 0 | 0 | 13,459 | 0× | 0× |
| Operazioni completate (totale) | op/s | 29.496,77 | 17.226,15 | 245.142,16 | 0,120× | 0,070× |
| Letture completate | op/s | 29.496,77 | 17.226,15 | 245.142,16 | 0,120× | 0,070× |
| Lettura completata · frequenza di servizio | op/s | 29.698,93 | 17.287,61 | 260.108,15 | 0,114× | 0,066× |
| Preparazione | ms | 34,354 | 57,195 | 22,406 | 1,533× | 2,553× |
| Durata totale del carico | ms | 8,679 | 14,861 | 1,044 | 8,311× | 14,231× |
| Scritture completate | op/s | 0 | 0 | 0 | — | — |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 256 | 256 | 256 | — | — |
| Lettura completata · P50 | µs | 33,292 | 57,375 | 3,708 | 8,978× | 15,473× |
| Lettura completata · P95 | µs | 35,500 | 61,333 | 4,250 | 8,353× | 14,431× |
| Lettura completata · P99 | µs | 39,333 | 66,459 | 6,667 | 5,900× | 9,968× |
| Lettura completata · minimo dei campioni | µs | 18,250 | 18,458 | 3,500 | 5,214× | 5,274× |
| Lettura completata · massimo dei campioni | µs | 50,375 | 80,209 | 17,250 | 2,920× | 4,650× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 256 | 256 | 256 | — | — |
| Scritture completate | unità | 0 | 0 | 0 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| File principale | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| Picco RSS | MiB | 9,516 | 11,578 | 6,891 | 1,381× | 1,680× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 0 | — | — |
| Potenza media attribuita | W | 1,2290 | 1,1363 | 1,3739 | 0,895× | 0,827× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 2 | 2 | 2 | 1× | 1× |
| CPU di sistema | ms | 1,486 | 3,083 | 0,345 | 4,307× | 8,936× |
| CPU totale | ms | 8,702 | 14,890 | 1,070 | 8,133× | 13,916× |
| CPU utente | ms | 7,209 | 11,830 | 0,725 | 9,943× | 16,317× |
| Occupazione CPU del processo | % | 100,34 | 100,19 | 102,46 | 0,979× | 0,978× |
| RSS corrente a fine telemetria | MiB | 9,422 | 11,484 | 6,859 | 1,374× | 1,674× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di scrittura attribuita | B/s | 0 | 0 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 10,666 | 16,885 | 1,459 | 7,309× | 11,570× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 14 | 15 | 4 | 3,500× | 3,750× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,516 | 11,578 | 6,891 | 1,381× | 1,680× |
| Intervallo wall della telemetria | ms | 8,679 | 14,861 | 1,044 | 8,311× | 14,231× |

### 10.000 righe, 2 partecipanti, 256 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | µs | 0 | 0 | 10,083 | 0× | 0× |
| Operazioni completate (totale) | op/s | 28.737,61 | 17.057,12 | 319.883,44 | 0,090× | 0,053× |
| Letture completate | op/s | 28.737,61 | 17.057,12 | 319.883,44 | 0,090× | 0,053× |
| Lettura completata · frequenza di servizio | op/s | 19.010,64 | 11.349,61 | 173.553,62 | 0,110× | 0,065× |
| Preparazione | ms | 34,343 | 59,436 | 17,975 | 1,911× | 3,307× |
| Durata totale del carico | ms | 17,816 | 30,017 | 1,601 | 11,131× | 18,754× |
| Scritture completate | op/s | 0 | 0 | 0 | — | — |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 512 | 512 | 512 | — | — |
| Lettura completata · P50 | µs | 35,062 | 58,396 | 4,292 | 8,169× | 13,606× |
| Lettura completata · P95 | µs | 36,875 | 60,625 | 12,083 | 3,052× | 5,017× |
| Lettura completata · P99 | µs | 38,583 | 64,333 | 14,917 | 2,587× | 4,313× |
| Lettura completata · minimo dei campioni | µs | 23,667 | 22,333 | 2,292 | 10,326× | 9,744× |
| Lettura completata · massimo dei campioni | ms | 9,218 | 15,241 | 0,030 | 309,415× | 511,594× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 512 | 512 | 512 | — | — |
| Scritture completate | unità | 0 | 0 | 0 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| File principale | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| Picco RSS | MiB | 9,641 | 11,641 | 7,062 | 1,365× | 1,648× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 0 | — | — |
| Potenza media attribuita | W | 1,2294 | 1,1388 | 1,9713 | 0,624× | 0,578× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 260 | 261 | 129 | 2,016× | 2,023× |
| CPU di sistema | ms | 3,774 | 6,802 | 1,048 | 3,601× | 6,490× |
| CPU totale | ms | 18,387 | 30,596 | 2,921 | 6,295× | 10,474× |
| CPU utente | ms | 14,637 | 23,807 | 1,873 | 7,815× | 12,711× |
| Occupazione CPU del processo | % | 103,47 | 101,94 | 184,62 | 0,560× | 0,552× |
| RSS corrente a fine telemetria | MiB | 9,469 | 11,484 | 7,016 | 1,350× | 1,637× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di scrittura attribuita | B/s | 0 | 0 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 21,904 | 34,234 | 3,150 | 6,953× | 10,867× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 20 | 20 | 11 | 1,818× | 1,818× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,641 | 11,641 | 7,062 | 1,365× | 1,648× |
| Intervallo wall della telemetria | ms | 17,816 | 30,017 | 1,601 | 11,131× | 18,754× |

### 10.000 righe, 4 partecipanti, 256 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | µs | 0 | 0 | 9,834 | 0× | 0× |
| Operazioni completate (totale) | op/s | 28.726,12 | 16.901,90 | 423.811,76 | 0,068× | 0,040× |
| Letture completate | op/s | 28.726,12 | 16.901,90 | 423.811,76 | 0,068× | 0,040× |
| Lettura completata · frequenza di servizio | op/s | 11.438,01 | 6.756,01 | 113.886,12 | 0,100× | 0,059× |
| Preparazione | ms | 32,153 | 59,083 | 19,290 | 1,667× | 3,063× |
| Durata totale del carico | ms | 35,647 | 60,585 | 2,416 | 14,754× | 25,075× |
| Scritture completate | op/s | 0 | 0 | 0 | — | — |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 1.024 | 1.024 | 1.024 | — | — |
| Lettura completata · P50 | µs | 34,709 | 58,792 | 6,688 | 5,190× | 8,791× |
| Lettura completata · P95 | µs | 35,958 | 60,750 | 21,167 | 1,699× | 2,870× |
| Lettura completata · P99 | µs | 38,500 | 63,834 | 30,542 | 1,261× | 2,090× |
| Lettura completata · minimo dei campioni | µs | 12,833 | 21,375 | 2,250 | 5,704× | 9,500× |
| Lettura completata · massimo dei campioni | ms | 26,990 | 45,282 | 0,052 | 516,561× | 866,644× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 1.024 | 1.024 | 1.024 | — | — |
| Scritture completate | unità | 0 | 0 | 0 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| File principale | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| Picco RSS | MiB | 9,688 | 11,719 | 7,453 | 1,300× | 1,572× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 0 | — | — |
| Potenza media attribuita | W | 1,2484 | 1,1452 | 3,3266 | 0,375× | 0,344× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 777 | 777 | 607 | 1,280× | 1,280× |
| CPU di sistema | ms | 8,451 | 14,787 | 3,416 | 2,474× | 4,329× |
| CPU totale | ms | 37,775 | 62,845 | 7,615 | 4,961× | 8,253× |
| CPU utente | ms | 29,324 | 48,056 | 4,175 | 7,024× | 11,510× |
| Occupazione CPU del processo | % | 105,97 | 103,76 | 312,16 | 0,339× | 0,332× |
| RSS corrente a fine telemetria | MiB | 9,469 | 11,516 | 7,391 | 1,281× | 1,558× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di scrittura attribuita | B/s | 0 | 0 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 44,501 | 69,385 | 8,091 | 5,500× | 8,575× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 30 | 32 | 25 | 1,200× | 1,280× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,688 | 11,719 | 7,453 | 1,300× | 1,572× |
| Intervallo wall della telemetria | ms | 35,647 | 60,585 | 2,416 | 14,754× | 25,075× |

### 10.000 righe, 8 partecipanti, 256 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | µs | 0 | 0 | 13,375 | 0× | 0× |
| Operazioni completate (totale) | op/s | 28.515,82 | 16.912,14 | 302.557,65 | 0,094× | 0,056× |
| Letture completate | op/s | 28.515,82 | 16.912,14 | 302.557,65 | 0,094× | 0,056× |
| Lettura completata · frequenza di servizio | op/s | 6.013,34 | 3.748,69 | 40.168,23 | 0,150× | 0,093× |
| Preparazione | ms | 34,401 | 57,092 | 20,792 | 1,655× | 2,746× |
| Durata totale del carico | ms | 71,820 | 121,096 | 6,769 | 10,610× | 17,890× |
| Scritture completate | op/s | 0 | 0 | 0 | — | — |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 2.048 | 2.048 | 2.048 | — | — |
| Lettura completata · P50 | µs | 34,583 | 58,834 | 16,562 | 2,088× | 3,552× |
| Lettura completata · P95 | µs | 36,750 | 60,333 | 73,750 | 0,498× | 0,818× |
| Lettura completata · P99 | µs | 44,084 | 63,292 | 111,584 | 0,395× | 0,567× |
| Lettura completata · minimo dei campioni | µs | 21,834 | 19,333 | 2,250 | 9,704× | 8,592× |
| Lettura completata · massimo dei campioni | ms | 56,841 | 106,365 | 0,211 | 269,709× | 504,696× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 2.048 | 2.048 | 2.048 | — | — |
| Scritture completate | unità | 0 | 0 | 0 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| File principale | MiB | 1,344 | 3,047 | 0,121 | 11,097× | 25,161× |
| Picco RSS | MiB | 9,938 | 11,812 | 8,297 | 1,198× | 1,424× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 0 | — | — |
| Potenza media attribuita | W | 1,2498 | 1,1552 | 2,8993 | 0,431× | 0,398× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 1.807 | 1.809 | 1.810 | 0,998× | 0,999× |
| CPU di sistema | ms | 17,994 | 30,469 | 28,589 | 0,629× | 1,066× |
| CPU totale | ms | 77,306 | 126,711 | 41,740 | 1,852× | 3,036× |
| CPU utente | ms | 59,128 | 96,242 | 12,960 | 4,562× | 7,426× |
| Occupazione CPU del processo | % | 107,64 | 104,64 | 618,47 | 0,174× | 0,169× |
| RSS corrente a fine telemetria | MiB | 9,547 | 11,594 | 8,156 | 1,170× | 1,421× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di scrittura attribuita | B/s | 0 | 0 | 0 | — | — |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 89,739 | 139,647 | 19,504 | 4,601× | 7,160× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 50 | 53 | 46 | 1,087× | 1,152× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 9,938 | 11,812 | 8,297 | 1,198× | 1,424× |
| Intervallo wall della telemetria | ms | 71,820 | 121,096 | 6,769 | 10,610× | 17,890× |

## Client concorrenti, letture e scritture

### 10.000 righe, 2 partecipanti, 32 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 4,079 | 0× | 0× |
| Operazioni completate (totale) | op/s | 126,34 | 131,37 | 515,95 | 0,245× | 0,255× |
| Operazioni completate, checkpoint finale incluso | op/s | 126,34 | 131,37 | 493,18 | 0,256× | 0,266× |
| Scritture completate, checkpoint finale incluso | op/s | 63,17 | 65,69 | 246,59 | 0,256× | 0,266× |
| Letture completate | op/s | 63,17 | 65,69 | 257,98 | 0,245× | 0,255× |
| Lettura completata · frequenza di servizio | op/s | 65,11 | 65,69 | 176.065,06 | 0,000370× | 0,000373× |
| Preparazione | ms | 31,782 | 55,225 | 22,295 | 1,426× | 2,477× |
| Durata totale del carico | ms | 506,558 | 487,163 | 124,042 | 4,084× | 3,927× |
| Scritture completate | op/s | 63,17 | 65,69 | 257,98 | 0,245× | 0,255× |
| Scrittura completata · frequenza di servizio | op/s | 63,55 | 65,92 | 258,05 | 0,246× | 0,255× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 32 | 32 | 32 | — | — |
| Lettura completata · P50 | µs | 48,146 | 57,687 | 4,126 | 11,670× | 13,983× |
| Lettura completata · P95 | ms | 166,700 | 0,108 | 0,011 | 14.817,744× | 9,582× |
| Lettura completata · minimo dei campioni | µs | 33,291 | 33,959 | 3,750 | 8,878× | 9,056× |
| Lettura completata · massimo dei campioni | ms | 337,044 | 480,727 | 0,036 | 9.472,064× | 13.510,011× |
| Scrittura completata · numero campioni | unità | 32 | 32 | 32 | — | — |
| Scrittura completata · P50 | ms | 15,673 | 15,009 | 3,980 | 3,938× | 3,771× |
| Scrittura completata · P95 | ms | 16,031 | 16,017 | 4,083 | 3,927× | 3,923× |
| Scrittura completata · minimo dei campioni | ms | 14,839 | 14,019 | 3,069 | 4,836× | 4,569× |
| Scrittura completata · massimo dei campioni | ms | 22,825 | 16,208 | 7,510 | 3,039× | 2,158× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 32 | 32 | 32 | — | — |
| Scritture completate | unità | 32 | 32 | 32 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 4,828 | 6,531 | 0,121 | 39,871× | 53,935× |
| File principale | MiB | 4,828 | 6,531 | 0,121 | 39,871× | 53,935× |
| Picco RSS | MiB | 10,141 | 11,906 | 7 | 1,449× | 1,701× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 1,683 | 1,244 | 3,645 | 0,462× | 0,341× |
| Potenza media attribuita | W | 0,0175 | 0,0387 | 0,0276 | 0,634× | 1,402× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 597 | 598 | 144 | 4,146× | 4,153× |
| CPU di sistema | ms | 20,695 | 13,123 | 3,354 | 6,170× | 3,913× |
| CPU totale | ms | 34,537 | 21,395 | 3,848 | 8,975× | 5,560× |
| CPU utente | ms | 13,369 | 8,272 | 0,494 | 27,063× | 16,745× |
| Occupazione CPU del processo | % | 6,82 | 4,39 | 3,06 | 2,227× | 1,435× |
| RSS corrente a fine telemetria | MiB | 9,906 | 11,797 | 6,953 | 1,425× | 1,697× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 8,125 | 8,125 | 0,441 | 18,407× | 18,407× |
| Velocità di scrittura attribuita | MiB/s | 16,040 | 16,678 | 3,559 | 4,507× | 4,687× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 8,862 | 18,657 | 3,418 | 2,593× | 5,458× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 55 | 41 | 5 | 11× | 8,200× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 10,141 | 11,906 | 7 | 1,449× | 1,701× |
| Intervallo wall della telemetria | ms | 506,558 | 487,163 | 124,042 | 4,084× | 3,927× |

### 10.000 righe, 4 partecipanti, 32 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 4,171 | 0× | 0× |
| Operazioni completate (totale) | op/s | 250,20 | 247,70 | 1.029,40 | 0,243× | 0,241× |
| Operazioni completate, checkpoint finale incluso | op/s | 250,20 | 247,70 | 995,52 | 0,251× | 0,249× |
| Scritture completate, checkpoint finale incluso | op/s | 62,55 | 61,92 | 248,88 | 0,251× | 0,249× |
| Letture completate | op/s | 187,65 | 185,77 | 772,05 | 0,243× | 0,241× |
| Lettura completata · frequenza di servizio | op/s | 62,72 | 90,35 | 81.882,55 | 0,000766× | 0,001× |
| Preparazione | ms | 35,370 | 59,057 | 21,139 | 1,673× | 2,794× |
| Durata totale del carico | ms | 511,581 | 516,763 | 124,344 | 4,114× | 4,156× |
| Scritture completate | op/s | 62,55 | 61,92 | 257,35 | 0,243× | 0,241× |
| Scrittura completata · frequenza di servizio | op/s | 63,06 | 62,72 | 257,53 | 0,245× | 0,244× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 96 | 96 | 96 | — | — |
| Lettura completata · P50 | µs | 56,333 | 68,084 | 7,708 | 7,308× | 8,832× |
| Lettura completata · P95 | ms | 30,623 | 17,222 | 0,036 | 840,910× | 472,935× |
| Lettura completata · minimo dei campioni | µs | 36,916 | 42 | 2,875 | 12,840× | 14,609× |
| Lettura completata · massimo dei campioni | ms | 480,744 | 484,537 | 0,057 | 8.415,648× | 8.482,047× |
| Scrittura completata · numero campioni | unità | 32 | 32 | 32 | — | — |
| Scrittura completata · P50 | ms | 15,995 | 15,995 | 3,969 | 4,030× | 4,030× |
| Scrittura completata · P95 | ms | 16,018 | 16,041 | 4,133 | 3,876× | 3,881× |
| Scrittura completata · minimo dei campioni | ms | 14,956 | 14,961 | 3,060 | 4,888× | 4,889× |
| Scrittura completata · massimo dei campioni | ms | 16,026 | 18,202 | 7,323 | 2,189× | 2,486× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 96 | 96 | 96 | — | — |
| Scritture completate | unità | 32 | 32 | 32 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 4,828 | 6,516 | 0,121 | 39,871× | 53,806× |
| File principale | MiB | 4,828 | 6,516 | 0,121 | 39,871× | 53,806× |
| Picco RSS | MiB | 10,266 | 12,250 | 7,297 | 1,407× | 1,679× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 1,683 | 1,247 | 3,645 | 0,462× | 0,342× |
| Potenza media attribuita | W | 0,0112 | 0,0118 | 0,0192 | 0,583× | 0,616× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 668 | 655 | 193 | 3,461× | 3,394× |
| CPU di sistema | ms | 25,288 | 26,655 | 5,470 | 4,623× | 4,873× |
| CPU totale | ms | 44,822 | 47,467 | 6,784 | 6,607× | 6,997× |
| CPU utente | ms | 19,534 | 20,812 | 1,301 | 15,015× | 15,997× |
| Occupazione CPU del processo | % | 8,73 | 9,20 | 5,13 | 1,702× | 1,794× |
| RSS corrente a fine telemetria | MiB | 9,984 | 11,984 | 7,219 | 1,383× | 1,660× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 8,125 | 8,125 | 0,441 | 18,407× | 18,407× |
| Velocità di scrittura attribuita | MiB/s | 15,882 | 15,723 | 3,550 | 4,474× | 4,429× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 5,713 | 6,092 | 2,485 | 2,299× | 2,452× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 66 | 65 | 10 | 6,600× | 6,500× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 10,266 | 12,250 | 7,297 | 1,407× | 1,679× |
| Intervallo wall della telemetria | ms | 511,581 | 516,763 | 124,344 | 4,114× | 4,156× |

### 10.000 righe, 8 partecipanti, 32 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 4,170 | 0× | 0× |
| Operazioni completate (totale) | op/s | 493,98 | 488,88 | 2.068,18 | 0,239× | 0,236× |
| Operazioni completate, checkpoint finale incluso | op/s | 493,98 | 488,88 | 2.000,92 | 0,247× | 0,244× |
| Scritture completate, checkpoint finale incluso | op/s | 61,75 | 61,11 | 250,12 | 0,247× | 0,244× |
| Letture completate | op/s | 432,23 | 427,77 | 1.809,66 | 0,239× | 0,236× |
| Lettura completata · frequenza di servizio | op/s | 239,26 | 100,00 | 43.335,96 | 0,006× | 0,002× |
| Preparazione | ms | 33,496 | 59,823 | 22,020 | 1,521× | 2,717× |
| Durata totale del carico | ms | 518,242 | 523,643 | 123,780 | 4,187× | 4,230× |
| Scritture completate | op/s | 61,75 | 61,11 | 258,52 | 0,239× | 0,236× |
| Scrittura completata · frequenza di servizio | op/s | 62,57 | 61,13 | 258,76 | 0,242× | 0,236× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 224 | 224 | 224 | — | — |
| Lettura completata · P50 | µs | 48,584 | 68,334 | 13,458 | 3,610× | 5,078× |
| Lettura completata · P95 | ms | 30,490 | 73,373 | 0,079 | 383,927× | 923,891× |
| Lettura completata · P99 | ms | 84,720 | 242,890 | 0,125 | 678,664× | 1.945,723× |
| Lettura completata · minimo dei campioni | µs | 20,458 | 5,917 | 2,667 | 7,671× | 2,219× |
| Lettura completata · massimo dei campioni | ms | 362,041 | 242,905 | 0,137 | 2.645,860× | 1.775,196× |
| Scrittura completata · numero campioni | unità | 32 | 32 | 32 | — | — |
| Scrittura completata · P50 | ms | 15,995 | 15,986 | 3,975 | 4,024× | 4,021× |
| Scrittura completata · P95 | ms | 19,049 | 20,995 | 4,162 | 4,576× | 5,044× |
| Scrittura completata · minimo dei campioni | ms | 13,963 | 14,137 | 2,997 | 4,659× | 4,717× |
| Scrittura completata · massimo dei campioni | ms | 22,965 | 26,974 | 6,653 | 3,452× | 4,054× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 224 | 224 | 224 | — | — |
| Scritture completate | unità | 32 | 32 | 32 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 4,734 | 6,406 | 0,121 | 39,097× | 52,903× |
| File principale | MiB | 4,734 | 6,406 | 0,121 | 39,097× | 52,903× |
| Picco RSS | MiB | 10,406 | 12,594 | 7,844 | 1,327× | 1,606× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 1,716 | 1,268 | 3,645 | 0,471× | 0,348× |
| Potenza media attribuita | W | 0,0154 | 0,0266 | 0,0328 | 0,470× | 0,811× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 815 | 826 | 319 | 2,555× | 2,589× |
| CPU di sistema | ms | 28,752 | 24,748 | 8,380 | 3,431× | 2,953× |
| CPU totale | ms | 53,278 | 48,327 | 10,848 | 4,911× | 4,455× |
| CPU utente | ms | 24,454 | 23,703 | 2,474 | 9,884× | 9,581× |
| Occupazione CPU del processo | % | 10,08 | 9,29 | 8,76 | 1,150× | 1,061× |
| RSS corrente a fine telemetria | MiB | 9,953 | 12,062 | 7,688 | 1,295× | 1,569× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 8,125 | 8,125 | 0,441 | 18,407× | 18,407× |
| Velocità di scrittura attribuita | MiB/s | 15,678 | 15,516 | 3,566 | 4,396× | 4,351× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 8,133 | 13,825 | 4,058 | 2,004× | 3,407× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 84 | 88 | 18 | 4,667× | 4,889× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 10,406 | 12,594 | 7,844 | 1,327× | 1,606× |
| Intervallo wall della telemetria | ms | 518,242 | 523,643 | 123,780 | 4,187× | 4,230× |

### 1.000 righe, 2 partecipanti, 128 tentativi per client

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 4,607 | 0× | 0× |
| Operazioni completate (totale) | op/s | 121,58 | 121,30 | 526,14 | 0,231× | 0,231× |
| Operazioni completate, checkpoint finale incluso | op/s | 121,58 | 121,30 | 521,56 | 0,233× | 0,233× |
| Scritture completate, checkpoint finale incluso | op/s | 60,79 | 60,65 | 260,78 | 0,233× | 0,233× |
| Letture completate | op/s | 60,79 | 60,65 | 263,07 | 0,231× | 0,231× |
| Lettura completata · frequenza di servizio | op/s | 359,71 | 641,07 | 202.211,05 | 0,002× | 0,003× |
| Preparazione | ms | 28,223 | 46,035 | 14,771 | 1,911× | 3,117× |
| Durata totale del carico | s | 2,106 | 2,111 | 0,487 | 4,328× | 4,338× |
| Scritture completate | op/s | 60,79 | 60,65 | 263,07 | 0,231× | 0,231× |
| Scrittura completata · frequenza di servizio | op/s | 60,79 | 60,65 | 263,10 | 0,231× | 0,231× |

#### Distribuzioni di latenza

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Lettura completata · numero campioni | unità | 128 | 128 | 128 | — | — |
| Lettura completata · P50 | µs | 43,458 | 59,834 | 4,375 | 9,933× | 13,676× |
| Lettura completata · P95 | µs | 106 | 84,084 | 7 | 15,143× | 12,012× |
| Lettura completata · P99 | ms | 32,975 | 15,820 | 0,012 | 2.664,683× | 1.278,387× |
| Lettura completata · minimo dei campioni | µs | 33,208 | 18,625 | 4,125 | 8,050× | 4,515× |
| Lettura completata · massimo dei campioni | ms | 205,055 | 159,199 | 0,032 | 6.407,958× | 4.974,974× |
| Scrittura completata · numero campioni | unità | 128 | 128 | 128 | — | — |
| Scrittura completata · P50 | ms | 16,021 | 16,035 | 3,977 | 4,029× | 4,032× |
| Scrittura completata · P95 | ms | 17,024 | 17,995 | 4,033 | 4,221× | 4,462× |
| Scrittura completata · P99 | ms | 19,020 | 23,009 | 4,216 | 4,512× | 5,458× |
| Scrittura completata · minimo dei campioni | ms | 13,989 | 14,111 | 2,886 | 4,846× | 4,889× |
| Scrittura completata · massimo dei campioni | ms | 23,987 | 24,012 | 8,565 | 2,801× | 2,804× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Letture completate | unità | 128 | 128 | 128 | — | — |
| Scritture completate | unità | 128 | 128 | 128 | — | — |
| Letture con esito busy | unità | 0 | 0 | 0 | — | — |
| Scritture con esito busy | unità | 0 | 0 | 0 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 13,219 | 13,219 | 0,020 | 676,800× | 676,800× |
| File principale | MiB | 12,578 | 12,734 | 0,020 | 644× | 652× |
| Picco RSS | MiB | 8,469 | 8,844 | 6,891 | 1,229× | 1,283× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 2,584 | 2,552 | 89,800 | 0,029× | 0,028× |
| Potenza media attribuita | W | 0,0080 | 0,0089 | 0,0076 | 1,055× | 1,174× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 2.403 | 2.432 | 542 | 4,434× | 4,487× |
| CPU di sistema | ms | 96,046 | 99,136 | 25,166 | 3,816× | 3,939× |
| CPU totale | ms | 162,402 | 165,761 | 28,592 | 5,680× | 5,797× |
| CPU utente | ms | 66,356 | 66,625 | 3,460 | 19,178× | 19,256× |
| Occupazione CPU del processo | % | 7,71 | 7,85 | 5,86 | 1,316× | 1,340× |
| RSS corrente a fine telemetria | MiB | 8,266 | 8,688 | 6,844 | 1,208× | 1,269× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 32,500 | 32,500 | 1,754 | 18,530× | 18,530× |
| Velocità di scrittura attribuita | MiB/s | 15,435 | 15,399 | 3,605 | 4,282× | 4,272× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 17,167 | 18,861 | 3,750 | 4,577× | 5,029× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 61 | 54 | 6 | 10,167× | 9× |
| Page-in | unità | 0 | 0 | 0 | — | — |
| Picco RSS del processo a fine telemetria | MiB | 8,469 | 8,844 | 6,891 | 1,229× | 1,283× |
| Intervallo wall della telemetria | s | 2,106 | 2,111 | 0,487 | 4,328× | 4,338× |

## Recupero dopo perdita del processo

### 1.000 righe

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 6,641 | 0× | 0× |
| Preparazione e interruzione del processo figlio | ms | 46,644 | 62,260 | 27,945 | 1,669× | 2,228× |
| Riapertura | ms | 4,087 | 3,463 | 0,568 | 7,193× | 6,094× |
| Preparazione | ms | 46,644 | 62,260 | 27,945 | 1,669× | 2,228× |
| Verifica dei risultati | µs | 411,083 | 504 | 185,958 | 2,211× | 2,710× |
| Durata totale del recupero nel processo padre | ms | 4,752 | 3,901 | 7,648 | 0,621× | 0,510× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | KiB | 400 | 704 | 20 | 20× | 35,200× |
| File principale prima della riapertura | KiB | 400 | 704 | 20 | 20× | 35,200× |
| File principale | KiB | 400 | 704 | 20 | 20× | 35,200× |
| Picco RSS | MiB | 6,719 | 6,844 | 6,734 | 0,998× | 1,016× |
| WAL prima della riapertura | KiB | 0 | 0 | 4,055 | 0× | 0× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 3,200 | 0× | 0× |
| Potenza media attribuita | W | 0,0447 | 0,0498 | 0,1271 | 0,352× | 0,392× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 3 | 3 | 11 | 0,273× | 0,273× |
| CPU di sistema | µs | 374 | 379 | 757 | 0,494× | 0,501× |
| CPU totale | ms | 0,767 | 0,838 | 1,086 | 0,706× | 0,772× |
| CPU utente | µs | 393 | 459 | 329 | 1,195× | 1,395× |
| Occupazione CPU del processo | % | 18,37 | 19,77 | 14,20 | 1,294× | 1,392× |
| RSS corrente a fine telemetria | MiB | 6,719 | 6,844 | 6,719 | 1× | 1,019× |
| Byte letti attribuiti dal sistema | KiB | 0 | 0 | 16 | 0× | 0× |
| Velocità di lettura attribuita | MiB/s | 0 | 0 | 2,043 | 0× | 0× |
| Byte scritti attribuiti dal sistema | KiB | 0 | 0 | 64 | 0× | 0× |
| Velocità di scrittura attribuita | MiB/s | 0 | 0 | 8,172 | 0× | 0× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | µJ | 206,666 | 181,744 | 998,414 | 0,207× | 0,182× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 82 | 89 | 85 | 0,965× | 1,047× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 6,719 | 6,844 | 6,734 | 0,998× | 1,016× |
| Intervallo wall della telemetria | ms | 4,752 | 3,901 | 7,648 | 0,621× | 0,510× |

### 10.000 righe

3 osservazioni indipendenti per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Checkpoint | ms | 0 | 0 | 7,059 | 0× | 0× |
| Preparazione e interruzione del processo figlio | ms | 57,520 | 81,016 | 33,483 | 1,718× | 2,420× |
| Riapertura | ms | 4,410 | 4,138 | 0,572 | 7,708× | 7,232× |
| Preparazione | ms | 57,520 | 81,016 | 33,483 | 1,718× | 2,420× |
| Verifica dei risultati | ms | 3,041 | 3,226 | 1,685 | 1,805× | 1,915× |
| Durata totale del recupero nel processo padre | ms | 7,457 | 7,328 | 9,636 | 0,774× | 0,760× |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 1,453 | 3,141 | 0,121 | 12× | 25,935× |
| File principale prima della riapertura | MiB | 1,453 | 3,141 | 0,121 | 12× | 25,935× |
| File principale | MiB | 1,453 | 3,141 | 0,121 | 12× | 25,935× |
| Picco RSS | MiB | 8,125 | 8,281 | 8,219 | 0,989× | 1,008× |
| WAL prima della riapertura | KiB | 0 | 0 | 4,055 | 0× | 0× |
| WAL finale | B | 0 | 0 | 0 | — | — |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 0 | 0 | 0,516 | 0× | 0× |
| Potenza media attribuita | W | 0,0275 | 0,0279 | 0,3046 | 0,090× | 0,092× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 4 | 4 | 11 | 0,364× | 0,364× |
| CPU di sistema | µs | 629 | 721 | 994 | 0,633× | 0,725× |
| CPU totale | ms | 3,359 | 3,559 | 2,573 | 1,305× | 1,383× |
| CPU utente | ms | 2,738 | 2,822 | 1,587 | 1,725× | 1,778× |
| Occupazione CPU del processo | % | 45,05 | 47,87 | 27,30 | 1,650× | 1,754× |
| RSS corrente a fine telemetria | MiB | 8,125 | 8,281 | 8,188 | 0,992× | 1,011× |
| Byte letti attribuiti dal sistema | KiB | 0 | 0 | 16 | 0× | 0× |
| Velocità di lettura attribuita | MiB/s | 0 | 0 | 1,622 | 0× | 0× |
| Byte scritti attribuiti dal sistema | KiB | 0 | 0 | 64 | 0× | 0× |
| Velocità di scrittura attribuita | MiB/s | 0 | 0 | 6,486 | 0× | 0× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita | mJ | 0,205 | 0,208 | 2,930 | 0,070× | 0,071× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 172 | 181 | 179 | 0,961× | 1,011× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 8,125 | 8,281 | 8,219 | 0,989× | 1,008× |
| Intervallo wall della telemetria | ms | 7,457 | 7,328 | 9,636 | 0,774× | 0,760× |

## Dataset partizionati di grandi dimensioni

### 32 MiB di payload logico (entro la RAM fisica)

Una osservazione indipendente per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Commit e checkpoint | ms | 117,199 | 118,005 | 74,686 | 1,569× | 1,580× |
| Consolidamento | ms | 0 | 161,985 | 0 | — | — |
| Caricamento SQL | ms | 29,016 | 28,147 | 103,821 | 0,279× | 0,271× |
| Durata totale del caricamento | ms | 169,924 | 334,816 | 190,174 | 0,894× | 1,761× |
| Lettura del payload logico | GiB/s | 0,764 | 0,780 | 2,538 | 0,301× | 0,307× |
| Lettura logica con aperture e verifica | GiB/s | 0,656 | 0,656 | 1,973 | 0,332× | 0,333× |
| Scansione e materializzazione | ms | 40,909 | 40,051 | 12,314 | 3,322× | 3,253× |
| Aperture durante scansione | ms | 4,001 | 4,785 | 0,514 | 7,791× | 9,318× |
| Durata totale della scansione | ms | 47,653 | 47,604 | 15,836 | 3,009× | 3,006× |
| Preparazione | ms | 23,627 | 26,612 | 11,242 | 2,102× | 2,367× |
| Verifica dei risultati | ms | 2,678 | 2,698 | 2,600 | 1,030× | 1,038× |
| Durata totale del carico | ms | 217,577 | 382,420 | 206,011 | 1,056× | 1,856× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Payload logico verificato | MiB | 32 | 32 | 32 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | MiB | 40,219 | 80,312 | 32,133 | 1,252× | 2,499× |
| File principale | MiB | 40,219 | 80,312 | 32,133 | 1,252× | 2,499× |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 4,591 | 4,197 | 2,027 | 2,265× | 2,071× |
| Scrittura attribuita per byte di payload logico SQL | × | 5,771 | 10,534 | 2,035 | 2,835× | 5,175× |
| Potenza media attribuita | W | 0,6140 | 0,6172 | 1,1165 | 0,550× | 0,553× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 53 | 233 | 28 | 1,893× | 8,321× |
| CPU totale per riga logica del carico | ns/riga | 644.539,06 | 1.157.406,25 | 711.160,16 | 0,906× | 1,627× |
| CPU di sistema | ms | 107,719 | 196,864 | 158,544 | 0,679× | 1,242× |
| CPU totale | ms | 165,002 | 296,296 | 182,057 | 0,906× | 1,627× |
| CPU utente | ms | 57,283 | 99,432 | 23,513 | 2,436× | 4,229× |
| Occupazione CPU del processo | % | 75,84 | 77,48 | 88,37 | 0,858× | 0,877× |
| RSS corrente a fine telemetria | MiB | 51,219 | 51,297 | 45,250 | 1,132× | 1,134× |
| Byte letti attribuiti dal sistema | B | 0 | 0 | 0 | — | — |
| Velocità di lettura attribuita | B/s | 0 | 0 | 0 | — | — |
| Byte scritti attribuiti dal sistema | MiB | 184,664 | 337,082 | 65,133 | 2,835× | 5,175× |
| Velocità di scrittura attribuita | MiB/s | 848,731 | 881,443 | 316,162 | 2,684× | 2,788× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita per GiB di payload logico | J/GiB | 4,275 | 7,553 | 7,360 | 0,581× | 1,026× |
| Energia attribuita | mJ | 133,585 | 236,035 | 230,011 | 0,581× | 1,026× |
| Energia attribuita per riga logica del carico | nJ/riga | 521.815,33 | 922.012,79 | 898.478,52 | 0,581× | 1,026× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 2.933 | 2.938 | 2.561 | 1,145× | 1,147× |
| Page-in | unità | 1 | 1 | 4 | 0,250× | 0,250× |
| Picco RSS del processo a fine telemetria | MiB | 51,219 | 51,297 | 45,266 | 1,132× | 1,133× |
| Intervallo wall della telemetria | ms | 217,577 | 382,420 | 206,011 | 1,056× | 1,856× |

### 17 GiB di payload logico (sopra la RAM fisica)

Una osservazione indipendente per motore. Rapporti non definiti o non pertinenti: —.

#### Durate e throughput

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Commit e checkpoint | s | 105,039 | 110,434 | 53,561 | 1,961× | 2,062× |
| Consolidamento | s | 0 | 137,763 | 0 | — | — |
| Caricamento SQL | s | 15,420 | 15,354 | 55,871 | 0,276× | 0,275× |
| Durata totale del caricamento | s | 135,334 | 278,529 | 115,266 | 1,174× | 2,416× |
| Lettura del payload logico | GiB/s | 0,219 | 0,204 | 1,201 | 0,182× | 0,170× |
| Lettura logica con aperture e verifica | GiB/s | 0,205 | 0,186 | 1,055 | 0,194× | 0,176× |
| Scansione e materializzazione | s | 77,748 | 83,430 | 14,153 | 5,494× | 5,895× |
| Aperture durante scansione | s | 3,650 | 6,476 | 0,360 | 10,147× | 18,002× |
| Durata totale della scansione | s | 82,892 | 91,407 | 16,110 | 5,145× | 5,674× |
| Preparazione | s | 14,840 | 14,942 | 5,565 | 2,667× | 2,685× |
| Verifica dei risultati | s | 1,460 | 1,468 | 1,419 | 1,029× | 1,035× |
| Durata totale del carico | s | 218,225 | 369,936 | 131,376 | 1,661× | 2,816× |

#### Esiti e volumi

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Payload logico verificato | GiB | 17 | 17 | 17 | — | — |

#### Memoria e occupazione

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Spazio allocato dal filesystem | GiB | 21,366 | 42,682 | 17,071 | 1,252× | 2,500× |
| File principale | GiB | 21,366 | 42,666 | 17,071 | 1,252× | 2,499× |

#### Telemetria del processo

| Indicatore | Unità | V3 delta | V3 consolidato | Riferimento | Delta/rif. | Consol./rif. |
|---|---|---:|---:|---:|---:|---:|
| Scrittura attribuita per byte del file principale finale | × | 4,590 | 4,197 | 2,026 | 2,265× | 2,071× |
| Scrittura attribuita per byte di payload logico SQL | × | 5,769 | 10,533 | 2,035 | 2,835× | 5,176× |
| Potenza media attribuita | W | 0,3536 | 0,3630 | 0,9336 | 0,379× | 0,389× |
| Operazioni di input contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Frequenza operazioni di blocco attribuite | op/s | 0 | 0 | 0 | — | — |
| Operazioni di output contate dal sistema | unità | 0 | 0 | 0 | — | — |
| Cambi di contesto | unità | 754.514 | 861.964 | 89.479 | 8,432× | 9,633× |
| CPU totale per riga logica del carico | ns/riga | 667.393,19 | 1.192.404,89 | 710.976,76 | 0,939× | 1,677× |
| CPU di sistema | s | 61,801 | 111,733 | 86,548 | 0,714× | 1,291× |
| CPU totale | s | 92,944 | 166,059 | 99,013 | 0,939× | 1,677× |
| CPU utente | s | 31,142 | 54,326 | 12,465 | 2,498× | 4,358× |
| Occupazione CPU del processo | % | 42,59 | 44,89 | 75,37 | 0,565× | 0,596× |
| RSS corrente a fine telemetria | MiB | 55,984 | 49,062 | 46,562 | 1,202× | 1,054× |
| Byte letti attribuiti dal sistema | GiB | 21,339 | 21,373 | 17,072 | 1,250× | 1,252× |
| Velocità di lettura attribuita | MiB/s | 100,132 | 59,162 | 133,066 | 0,753× | 0,445× |
| Byte scritti attribuiti dal sistema | GiB | 98,081 | 179,060 | 34,591 | 2,835× | 5,176× |
| Velocità di scrittura attribuita | MiB/s | 460,235 | 495,645 | 269,617 | 1,707× | 1,838× |
| Disponibilità del contatore energia | 0/1 | 1 | 1 | 1 | — | — |
| Energia attribuita per GiB di payload logico | J/GiB | 4,539 | 7,900 | 7,215 | 0,629× | 1,095× |
| Energia attribuita | J | 77,161 | 134,297 | 122,653 | 0,629× | 1,095× |
| Energia attribuita per riga logica del carico | nJ/riga | 554.059,21 | 964.336,36 | 880.721,54 | 0,629× | 1,095× |
| Disponibilità del contatore page fault | 0/1 | 1 | 1 | 1 | — | — |
| Page fault | unità | 4.229 | 8.294 | 7.541 | 0,561× | 1,100× |
| Page-in | unità | 1 | 1 | 8 | 0,125× | 0,125× |
| Picco RSS del processo a fine telemetria | MiB | 55,984 | 82,234 | 46,578 | 1,202× | 1,766× |
| Intervallo wall della telemetria | s | 218,225 | 369,936 | 131,376 | 1,661× | 2,816× |
