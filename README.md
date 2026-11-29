<div align="center">

# GlifiStore

### Un database. Tutti i tuoi dati.

Transazioni e analisi, nello stesso motore.<br>
Progettato per vivere dentro la tua applicazione.

**C++23 · Embedded · Relazionale · HTAP**

[Il progetto](docs/architecture.md) · [Lo sviluppo](docs/roadmap.md) · [Le verifiche](docs/status.md)

</div>

---

## Tutto parte da un file.

Un file `.gsdb` per i dati. Un WAL separato per il recupero. Nessun server da
amministrare. Nessun servizio esterno da avviare.

GlifiStore nasce per portare operazioni quotidiane e analisi nello stesso database
locale. Con un solo catalogo, un solo sistema transazionale e un formato binario
esplicito e versionato.

## Scrivere per righe. Leggere per colonne.

I dati recenti entrano nel Delta Store. Quelli consolidati passano a segmenti
colonnari immutabili. Uno snapshot comune tiene insieme entrambe le rappresentazioni.

È la direzione del motore: meno duplicazione, scritture agili e scansioni pensate
per grandi quantità di dati.

```sql
CREATE TABLE fatture (
    id       BIGINT PRIMARY KEY,
    cliente  BIGINT,
    importo  DOUBLE
) STORAGE HYBRID;
```

`ROW`, `COLUMN` e `HYBRID` esprimono l'intento di ogni tabella.
`AUTO` arriverà dopo la stabilizzazione del motore.

## Tre parti. Un progetto.

**Grammar.** Dalla grammatica EBNF agli strumenti SQL. Tutto in C++23.

**Storage.** Byte, pagine e persistenza. Contratti espliciti fino al disco.

**Engine.** Catalogo, transazioni ed esecuzione. Una sola visione dei dati.

## La fiducia si costruisce.

Requisiti collegati al codice. Test collegati ai requisiti. Evidenze conservate.
Errori e limiti dichiarati.

Il processo di sviluppo è ispirato a **DO-178C** e descritto nel
[piano di assurance](docs/assurance.md). La certificazione non è acquisita e
nessun livello DAL è assegnato.

## Si comincia da macOS.

Il primo traguardo è il prodotto completo su macOS. Foundation, SQL, transazioni,
storage ibrido e ottimizzazione sono le fasi che lo compongono.

**Oggi GlifiStore è un prototipo architetturale in sviluppo.** Il repository contiene
le prime implementazioni e i relativi test. Il motore HTAP completo, le prestazioni
obiettivo e la qualificazione della durabilità restano da dimostrare.

Lo [stato delle verifiche](docs/status.md) distingue le implementazioni dai risultati
verificati. La [roadmap](docs/roadmap.md) descrive ciò che resta da costruire.

## Compila. Esplora. Costruisci.

Servono CMake 3.25 o successivo e un compilatore con libreria standard C++23,
incluso `std::expected`. Implementazione, generatore e test sono C++23.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Nessuna libreria esterna richiesta a runtime, oltre al runtime C++ e alle API
del sistema operativo.

---

[Architettura](docs/architecture.md) · [API e transazioni](docs/spec/client-semantics-v1.md) ·
[Formato `.gsdb`](docs/spec/storage-v1.md) · [Contribuire](docs/development/code-style.md)

Licenza [BSD 3-Clause](LICENSE).
