# Ottimizzazioni native di parsing, append e storage

Apple M4 arm64, macOS 27.2.1 (26B131), SDK 27.2, APFS su SSD interno.
C++23 con Apple Clang 21.0.0, `-O3 -DNDEBUG` in Release e un worker.
La baseline è `4b20a3be1ef261df8da2787de67ec0ed3a6a5626`. Il commit candidato
è `4d6d87b5a8ca034d0adf60ba7dffb28e202d13b3`. I digest identificano i file dei due profili. Le misure usano fixture
verificate con dati generati indipendentemente e alternano gli ordini.
Le scritture su file includono l'equivalente intervallo fino al ritiro del
WAL. La libreria di riferimento usata nel confronto è 3.54.1.

## Percorso SQL completo

Il carico usa due colonne BIGINT non nulle senza chiave primaria,
INSERT posizionali con parametri in gruppi di al massimo 128 righe e
una transazione. Ogni riga della tabella seguente riporta la mediana
di 27 osservazioni verificate per variante. I valori sono in millisecondi.

| Carico | GlifiStore prima | GlifiStore dopo | Riferimento nella serie candidata |
| --- | ---: | ---: | ---: |
| 1.000 righe in memoria | 0,497 | 0,242 | 0,272 |
| 50.000 righe in memoria | 23,985 | 10,344 | 13,071 |
| 100.000 righe in memoria | 47,820 | 21,218 | 26,554 |
| 50.000 righe su file | 40,941 | 26,935 | 28,921 |
| 100.000 righe su file | 67,920 | 39,938 | 46,845 |

Il controllo a 100.000 righe in memoria ricompila solo l'executor con
l'ammissione del batch BIGINT disattivata. Il resto della build è identico
alla candidata. Nelle 27 osservazioni per variante, il controllo
impiega 30,696 ms e la candidata 22,797 ms. Questa serie misura il
contributo incrementale dell'append dopo le altre modifiche.

Il picco RSS dell'intero processo, dalla creazione alla verifica
del risultato, è misurato in nove coppie a processo isolato per
ciascuno dei quattro scenari da 50.000 e 100.000 righe. Le mediane
a 100.000 righe sono identiche tra varianti a 11,141 MiB in memoria
e 13,078 MiB su file. A 50.000 righe, la mediana in memoria
passa da 6,828 a 6,844 MiB e quella su file rimane 7,906 MiB.

I controlli del singolo UPDATE su file hanno mediana 15,007 ms prima
e 15,002 ms dopo. Nel controllo in memoria la mediana passa da 5,00 a
5,75 µs, mentre il riferimento nella stessa serie passa da 4,08 a
4,92 µs. La variazione limita l'attribuzione della differenza alla
patch. I dati grezzi restano disponibili per confrontare le serie.

## Percorsi misurati in isolamento

- Lexer e parser. In nove coppie, il parsing completo di un INSERT da
  128 righe passa da 54,02 a 26,10 µs. Il parsing di un UPDATE passa
  da 739 a 597 ns. L'oracolo verifica token, offset e diagnosi su
  151.107 input in ciascuna modalità del lexer.
- Preparazione CRC32C di una sostituzione. Undici coppie misurano il
  controllo con due checksum e il calcolo fuso. A 4 KiB la mediana
  passa da 501 a 304 ns e a 16 KiB da 2.017 a 1.323 ns. Il massimo
  RSS della sonda è 2.326.528 B in ogni processo. Il tempo misura il
  calcolo, prima delle operazioni su disco.
- Apertura di blocchi BIGINT nullable. Su 256 righe la validazione
  a zero bit passa da 97,4 a 17,3 ns e a un bit da 291,4 a 17,7 ns.
  Il controllo nullable a tre righe sale da 10,2 a 16,7 ns. Il ramo
  a parole ammette almeno 64 righe. Il picco RSS mediano della sonda
  è 1.966.080 B in entrambe le versioni.

## Riproduzione e verifica

Le osservazioni di questa campagna restano nell'[archivio Git della revisione
`52ccbd4`](https://github.com/gipidevdor/GlifiStore/tree/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01). Le verifiche qui riportate
riguardano la sorgente candidata indicata sopra.

- [Distribuzioni SQL e RSS](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/summary.json) · [Osservazioni SQL](https://github.com/gipidevdor/GlifiStore/tree/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/raw) · [RSS grezzo](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/rss.jsonl)
- [Misure del frontend](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/lexer/summary.txt) · [Misure CRC32C](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/crc/crc32c-difference-summary.json) · [Misure dei blocchi nullable](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/column/summary.txt)
- [Riproduzione SQL e RSS](https://github.com/gipidevdor/GlifiStore/blob/52ccbd411946ea8a4034be1d93d7efd4e5ab3b8b/engineering/evidence/native-optimization-local-2026-12-01/reproduction.txt) · [Sorgenti verificati](SOURCE_SHA256SUMS) · [Ambiente](environment.log)
- [Equivalenza del lexer](lexer/verification.log) · [Test CRC32C nativo](crc/crc32c-difference-native-asan.log) · [Test CRC32C portabile](crc/crc32c-difference-portable-asan.log) · [Test dei blocchi nullable](column/asan-ubsan.log)
- [Test Release](release.log)

La sorgente integrata ha passato 72 test Release, 75 test ASan/UBSan
in Debug e 11 controlli ThreadSanitizer in un profilo separato.
L'installazione e il consumatore del pacchetto sono stati verificati.
I test includono l'append su un blocco parziale, i rifiuti con stato
privato preservato, la riapertura, il fallback portabile del checksum
e l'ordine dei diagnostici dei blocchi nullable.

- [ASan e UBSan](asan-ubsan.log) · [ThreadSanitizer](tsan.log) · [Consumatore installato](install-smoke.log)
