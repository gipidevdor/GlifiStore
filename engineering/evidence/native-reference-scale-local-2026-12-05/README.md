# GlifiStore e motore SQL di riferimento fino a 1.000.000 × 30

[RAPPORTO INTERATTIVO](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-reference-scale-local-2026-12-05/rapporto.html) · [Tabella completa](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-reference-scale-local-2026-12-05/summary.csv) ·
[Cartella di lavoro](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-reference-scale-local-2026-12-05/risultati-completi.xlsx) ·
[Tutti i campioni](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-reference-scale-local-2026-12-05/raw.jsonl) · [Ambiente e libreria collegata](environment.json)

I risultati originali sono archiviati nella revisione immutabile collegata.

Misure native Release su Apple M4 con 16 GiB, macOS 27.2.1 arm64 e Apple Clang
21.0.0. La libreria di riferimento collegata è alla versione 3.54.1.
Ogni confronto separa GlifiStore con il delta a righe, GlifiStore dopo
`consolidate()` e il motore di riferimento. Le varianti si eseguono in
processi distinti e ruotano nell'ordine delle tre repliche.

## Capacità e scenari

| Layout | Colonne | Righe richieste |
| --- | ---: | --- |
| Una tabella | 3 | 1.000 · 10.000 · 33.333 · 100.000 · 100.001 · 300.000 · 1.000.000 |
| Una tabella | 10 | 1.000 · 10.000 · 100.000 · 1.000.000 |
| Una tabella | 30 | 1.000 · 10.000 · 33.333 · 33.334 · 100.000 · 300.000 · 1.000.000 |
| Partizionato | 30 | 100.000 · 300.000 · 1.000.000 |

Ogni forma viene rilevata in memoria e su file. GlifiStore ammette fino a
100.000 righe per tabella e 1.000.000 di celle per catalogo. Con una tabella
a 30 colonne il limite è quindi 33.333 righe. Le prove a 100.001 × 3 e
33.334 × 30 caricano il prefisso ammesso, osservano il codice `limit` alla
riga seguente, annullano l'intero caricamento e controllano che il conteggio
commesso sia zero. Le richieste ancora più grandi conservano uno stato
`not_admitted` derivato dai limiti e valori di tempo e RSS assenti per
GlifiStore. Il motore di riferimento esegue tutte le forme a tabella singola.

Nel layout partizionato ciascuna partizione è una tabella in un database
separato. I tre profili usano gli stessi intervalli di chiavi e mantengono
tutti i database aperti nello stesso processo. La dimensione massima per
partizione è di 33.000 righe. Il caso da 1.000.000 ne apre 31. Il client
compone conteggi e aggregazioni tra le partizioni, indirizza il lookup
puntuale e concatena in ordine le porzioni della pagina larga. Il join
opera su due intervalli di 16 chiavi nella prima partizione.
[Modello del benchmark](../../../docs/spec/models/native-reference-scale.md)

## Risultati a 1.000.000 × 30

Mediane delle tre repliche con **lo stesso layout a 31 partizioni**. La
preparazione somma apertura, caricamento, commit ed eventuale checkpoint
o consolidamento. Le letture mostrano la latenza a caldo.

| Mezzo | Profilo | Pronto alla lettura (s) | Somma filtrata (ms) | Conteggio per gruppo (ms) | Picco RSS (MiB) |
| --- | --- | ---: | ---: | ---: | ---: |
| Memoria | GlifiStore con delta | 2,654 | 460,93 | 387,72 | 993,91 |
| Memoria | GlifiStore consolidato | 3,089 | 121,34 | 51,93 | 1.958,56 |
| Memoria | Riferimento | 3,000 | 33,37 | 138,39 | 126,06 |
| File | GlifiStore con delta | 4,543 | 558,90 | 439,72 | 1.257,39 |
| File | GlifiStore consolidato | 6,486 | 120,64 | 51,96 | 2.752,45 |
| File | Riferimento | 4,046 | 43,49 | 148,21 | 86,69 |

Il consolidamento richiede 0,500 s in memoria e 1,905 s su file. A questa
scala il conteggio per gruppo consolidato impiega circa 2,7 volte meno
tempo del riferimento in memoria e 2,9 volte meno su file. Il riferimento
è più rapido per somma filtrata, pagina larga e join in entrambe le
modalità, con picco RSS inferiore. GlifiStore è più rapido nel conteggio
totale e nel lookup puntuale. Su file il riferimento partizionato riapre in
24,34 ms, GlifiStore con delta in 480,44 ms e consolidato in 439,49 ms.
File principale e WAL occupano complessivamente 258,55 MiB nei due profili
GlifiStore e 90,04 MiB nel riferimento alla fine delle operazioni.

Per **una tabella singola da 1.000.000 × 30**, il motore di riferimento
prepara la fixture in 3,062 s in memoria e 3,390 s su file, con picchi
RSS rispettivamente di 124,80 e 11,53 MiB. Il massimo comune a 30 colonne
è **33.333 righe**. Su file, il tempo pronto alla lettura è 148,41 ms per
GlifiStore con delta, 215,98 ms per GlifiStore consolidato e 134,29 ms per
il riferimento. I tre picchi RSS sono rispettivamente 49,45, 137,64 e
10,09 MiB.

La campagna conserva 282 esecuzioni riuscite, otto prove di soglia e 24
combinazioni fuori limite dedotte dal contratto. Tutte le 10.152
esecuzioni dei sei carichi di lettura hanno eguagliato l'oracolo
della fixture. I risultati si possono esplorare per scala, modalità,
layout e operazione nel [rapporto interattivo](https://github.com/gipidevdor/GlifiStore/blob/c1ca723b68ca4cdd66ef6e0628f6855620498768/engineering/evidence/native-reference-scale-local-2026-12-05/rapporto.html).

## Metodo e interpretazione

- Dati deterministici, con chiave primaria intera e colonne `BIGINT NOT NULL`.
  La stessa istruzione parametrica inserisce fino a 32 righe alla volta.
  Un caricamento usa una transazione per tabella. Schema, caricamento e
  commit hanno cronometri separati.
- Sei letture ripetono lo stesso SQL per ciascun profilo. Contano le righe,
  sommano un sottoinsieme filtrato, contano per gruppo, leggono una chiave,
  restituiscono una pagina ordinata di 128 righe con tutte le colonne ed
  eseguono un equi-join circoscritto. Entrambe le API materializzano i
  risultati. Il riferimento prepara e lega i parametri a ogni chiamata.
  GlifiStore può riutilizzare la sua cache di sintassi. Ogni risultato
  viene confrontato per forma e valori esatti con l'oracolo della fixture.
  Gli hash dei risultati coincidono tra motori e repliche della stessa forma.
- Su file il riferimento usa WAL, `synchronous=FULL`, `fullfsync=ON`,
  `checkpoint_fullfsync=ON` e checkpoint automatico disabilitato. Il
  checkpoint esplicito TRUNCATE ha una misura propria. Il consolidamento
  GlifiStore ha una misura propria e comprende il commit in modalità file.
  La riapertura comprende la chiusura dei proprietari, una nuova apertura e
  una verifica successiva di conteggio e lookup. La cache del filesystem
  resta quella della sessione di misura.
- Il rollback cronometrato comprende apertura della transazione, modifica
  di una riga e rollback. Il lookup successivo verifica il valore originario.
  Per i rifiuti, il rollback chiude invece l'intero caricamento privato.
- Ogni processo registra la prima invocazione e cinque ripetizioni per
  query. Il valore caldo presentato è la mediana delle tre mediane per
  processo. Sono disponibili minimo e massimo delle repliche, nanosecondi
  individuali, RSS corrente dopo ogni fase e picco RSS del processo in byte.
  Il picco include carico, cache e risorse del processo. Le fasi nome per
  nome non includono il controllo dell'oracolo dopo le query.
- Si misurano il profilo nativo predefinito GlifiStore e le impostazioni
  effettive del riferimento registrate nell'ambiente. La campagna usa
  una sola chiamata client alla volta, chiavi dense e dati interi. Risultati
  e rapporto valgono per questo hardware, questi SQL e questi layout.

## Identità dell'eseguibile

Il record dell'ambiente riporta l'hash del binario Release misurato.
Dopo la raccolta si sono annotate le dichiarazioni che restituiscono
risultati verificabili con `[[nodiscard]]`. Una ricompilazione Release
ha prodotto un file oggetto del probe identico byte per byte a quello
della campagna. Entrambi gli hash sono nella configurazione di build.

## Verifica nativa

Il profilo ASan/UBSan ha superato 87 controlli, più il test del pacchetto
installato. Il profilo ThreadSanitizer ha superato 13 controlli. Il target di
misura compilato con ASan/UBSan ha passato 12 prove su memoria, file,
partizioni e rifiuto di soglia. Il rapporto HTML e il CSV si rigenerano
byte per byte dai dati conservati.

[ASan/UBSan](verification/verify-tests.log) ·
[Pacchetto](verification/verify-consumer.log) ·
[ThreadSanitizer](verification/races-tests.log) ·
[Probe strumentato](verification/scale-sanitized-smoke.log)

## Riproduzione

Dalla radice del repository, configurare il target opt-in con i parametri
annotati nella [configurazione di build](build-configuration.txt).

```sh
campaign=engineering/evidence/native-reference-scale-local-2026-12-05
cmake --preset release -G Ninja \
  "$(sed -n 's/^comparison-option=//p' "$campaign/build-configuration.txt")" \
  "$(sed -n 's/^reference-option=//p' "$campaign/build-configuration.txt")"
cmake --build --preset release --target glifistore_reference_scale
python3 engineering/evidence/native-reference-scale-local-2026-12-05/run.py
python3 engineering/evidence/native-reference-scale-local-2026-12-05/report.py
```

[Implementazione nativa](../../../benchmarks/reference_scale.cpp) ·
[Driver](run.py) · [Generatore](report.py) ·
[Hash dei sorgenti](SOURCE_SHA256SUMS) · [Hash dei risultati](SHA256SUMS)
