# Chapter 2. Programming and observing the database {#book_client}

@ref book_foundations "← Chapter 1" · @ref book_contents "Book contents" · @ref book_sql "Chapter 3 →"

@tableofcontents

## 2.1 Open the engine and choose an entry point {#book_client_entry}

The engine resides in the application's address space. The standalone CLI
uses the same library to acquire a database, accept one complete SQL statement
per line and group writes through its transaction commands. File mode creates
or opens a V3 main file and its write-ahead log (WAL). Memory mode creates an
independent, nonpersistent catalog. Although database files conventionally
use the `.gsdb` extension, format admission depends on their checked bytes.

The public factory `Database::open` returns `Result<Database>` and supplies a
handle only after open succeeds. A @ref glifistore::Database is move-only.
Its internal state can outlive the handle because active transactions share
its ownership. During a call, the handle must remain alive at a stable
location. File mode acquires an exclusive storage owner that active
transactions also retain. A new open requires the previous owners to release
that file. @ref glifistore::DatabaseOptions establishes worker limits and
execution preferences for the lifetime of the database owner.

| Entry point | Scope and acknowledged success |
| --- | --- |
| `Database::prepare` | Own the parsed syntax. Each use binds its own parameters and catalog without retaining a snapshot between calls. |
| `Database::explain` | Bind a SELECT against a committed snapshot and return the plan steps without executing the query. |
| `Database::query` | SELECT against a single committed snapshot, returning owned rows. |
| `Database::query_with_admission` | Autocommit SELECT with a stop token, a monotonic deadline or both. See @ref glifistore::ReadAdmission. |
| `Database::query_pages` | SELECT against the same kind of snapshot, returning an independent completed-result reader. |
| `Database::execute` | Implicit transaction. A successful mutation has committed prior to returning its count. |
| `Database::execute_pages` | Implicit transaction with paged result delivery, or an acknowledged mutation count. |
| `Database::begin_transaction` | An explicit thread-confined owner that pins a generation. |
| `Transaction::query`, `Transaction::query_pages` | SELECT against the retained view and its own writes. |
| `Transaction::execute`, `Transaction::execute_pages` | Evaluate and install successful statement effects privately. The transaction remains active. |
| `Transaction::commit` | Settle the active context. A successful writer makes its successor visible, and a successful read-only commit releases its pin. |
| `Transaction::rollback` | End the private context and release ownership. |
| `Database::consolidate` | Explicitly prepare and publish eligible column layouts or checked retained row placements. |
| `Database::reclaim_pages` | Certify safe V3 page addresses for later reuse, subject to the live-reader horizon. |

The query entry points admit SELECT statements. Each invocation binds its
own parameters and uses the catalog visible to its caller. After evaluation
succeeds, a statement that returns rows supplies either an owning `QueryResult`
or a `QueryPages` reader of the completed result.

@image html book-client-ownership.svg "Figure 2.1. The lifetime of the transaction pin, private writes, an independent result owner, and an individual borrowed cell."

[Open Figure 2.1 at full size](book-client-ownership.svg)

## 2.2 A reproducible experiment with private and committed views {#book_client_experiment}

The following experiment uses the admitted native toolchain and a fresh,
private scratch directory. Execute the commands from the repository root.
The @ref usage_guide describes the build prerequisites and installation
example in greater detail.

```sh
cmake --preset release
cmake --build --preset release --target glifistore
scratch=$(mktemp -d) || exit 1
build/glifistore "$scratch/meter.gsdb" <<'SQL'
CREATE TABLE meter (id BIGINT PRIMARY KEY, reading BIGINT) STORAGE HYBRID;
INSERT INTO meter VALUES (1, 42), (2, NULL), (3, 58);
SELECT COUNT(*), COUNT(reading), SUM(reading) FROM meter;
.begin
UPDATE meter SET reading = 18 WHERE id = 2;
SELECT COUNT(*), COUNT(reading), SUM(reading) FROM meter;
.rollback
SELECT COUNT(*), COUNT(reading), SUM(reading) FROM meter;
.consolidate
SELECT id, reading FROM meter ORDER BY id;
.quit
SQL
```

The SELECT results contain the following tab-separated fields, in the order
shown. Successful mutations and maintenance commands produce no additional
result rows.

| Checkpoint | Exact SELECT result |
| --- | --- |
| After the autocommit INSERT | `3  2  100` |
| After the private UPDATE | `3  3  118` |
| After rollback | `3  2  100` |
| After consolidation and ORDER BY | `(1, 42)`, `(2, NULL)`, `(3, 58)` |

Reopen the durable database after the first process has exited.

```sh
printf '%s\n' 'SELECT COUNT(*), COUNT(reading), SUM(reading) FROM meter;' |
  build/glifistore "$scratch/meter.gsdb"
```

The expected row is `(3, 2, 100)`. COUNT(*) is the cardinality of the live
relation, COUNT(reading) is the sum of indicators for non-NULL values, and
SUM adds those values. Rollback discards the private replacement and
reestablishes the view of the committed generation. Both sums lie within the
signed BIGINT range. Consolidation can change the physical locations of the
rows while preserving their logical identities and values.

To observe a rejected statement after a successful private edit, run another
session against the same scratch database.

```sh
build/glifistore "$scratch/meter.gsdb" <<'SQL'
.begin
INSERT INTO meter VALUES (4, 10);
INSERT INTO meter VALUES (5, 20), (1, 99);
SELECT id, reading FROM meter ORDER BY id;
.commit
.quit
SQL
```

The second INSERT violates the key constraint. The complete rejected INSERT
contributes neither row. The SELECT returns IDs 1, 2, 3 and 4, with reading
10 for 4. The first INSERT is still part of the private candidate, so the
subsequent successful commit publishes it. The CLI returns status 1 because
it remembers the earlier error even after commit succeeds. A later SELECT
from another process returns COUNT(*) = 4 and SUM(reading) = 110.

To formalize this behavior, let `V` denote the initial private candidate.
The first INSERT installs `V1`. The duplicate-key statement returns a
constraint error with `V1` as its successor relation. The subsequent commit
publishes `V1` if the commit guards pass. Identifying the boundary at which an
operation failed is therefore essential to recovery and application retry
logic.

After the experiment, when no handle remains live, remove only the scratch
directory acquired by the example.

```sh
rm -- "${scratch:?}/meter.gsdb" "$scratch/meter.gsdb.wal"
rmdir -- "$scratch"
```

The native oracles for the same kinds of behavior are the transaction tests
in `tests/engine_tests.cpp`, the V3 public tests in
`tests/v3_public_database_tests.cpp`, and the CLI cases invoked by CTest.
See the [client semantics model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md)
for the exact state and outcome rules. This experiment provides a small,
reproducible functional check of row, NULL, rollback, persistence and key
semantics.

A local execution of all four session checkpoints used the Release CLI built
from the archived accepted source of the 22 December 2026 campaign, commit
`d31846e04f5f00fac4b13ddeea11de848f3f4338`. Every observed result row, exit
status and duplicate-key diagnostic agreed with the stated expectations.
The [verification record](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/documentation-architecture-book-local-2026-12-22/README.md)
identifies the build, host, exact outcomes and scope of this functional experiment.

## 2.3 Embed with C++23 ownership and typed parameters {#book_client_embedding}

The installed example under `examples/quickstart` is the package consumer. It
uses `find_package(GlifiStore CONFIG REQUIRED)`, links `GlifiStore::Engine`,
includes `<glifistore/database.hpp>` and uses the `glifistore` namespace.

@include main.cpp

The engine represents values with `std::variant`. BIGINT maps to `std::int64_t`,
TEXT to an owning `std::string`, BOOLEAN to `bool`, and SQL NULL to
`std::monostate`. Exact temporal and DECIMAL alternatives carry typed
coordinates. SQL syntax and identifiers belong to the statement text. A
positional `?` receives one typed value from the argument sequence in encounter
order. Bound strings, including those containing quotes, use the value path.
This avoids encoding a data value as SQL syntax.

Typed `execute` overloads check supported scalar types before invoking the
statement. Integers must fit in BIGINT, and TEXT length is bounded to 1 MiB.
The span overload admits `std::span<const Value>` over a valid live sequence.
Keep its cells alive and unchanged through the synchronous call. The SQL
parser owns any text retained after parsing, including an admitted exact
input cache entry. `Row::get<T>` checks the exact active alternative, without
implicitly converting between integer, floating-point, decimal or text.

`QueryResult` owns its labels and rows. `Row::get<T>` returns a checked
`std::reference_wrapper<const T>` that borrows the stored cell. The reference
remains valid as long as the owning row and cell remain unchanged at a stable
address. To retain a value independently of its row, copy it while the borrow
is valid.

## 2.4 Bounded delivery with completed-result pages {#book_client_result}

Large result payloads incur the cost of evaluation and the cost of ownership
transfer. The engine first settles binding, evaluation, ordering, logical SQL
work and result limits. The public API subsequently transfers ownership to
the caller. `QueryPages` delivers the completed result in bounded batches.
File-backed results may occupy checked private scratch storage owned by the
reader, while memory-mode results remain resident. The reader is move-only
and thread-confined, and its result is independent of the database or
transaction.

The example below is a function that can be compiled with the installed
library. It consumes an ordered BIGINT projection, propagates both statement
and transfer errors and counts returned rows. The function assumes the
`meter` schema from the preceding experiment.

```cpp
glifistore::Result<std::size_t> count_meter_rows(const glifistore::Database& db) {
    auto pages = db.query_pages("SELECT id FROM meter ORDER BY id");
    if (!pages) {
        return std::unexpected(pages.error());
    }
    std::size_t count = 0;
    for (;;) {
        auto batch = pages->next();
        if (!batch) {
            return std::unexpected(batch.error());
        }
        if (!*batch) {
            return count;
        }
        for (const auto& row : **batch) {
            auto id = row.get<std::int64_t>(0);
            if (!id) {
                return std::unexpected(id.error());
            }
            ++count;
        }
    }
}
```

The count is bounded by the 100,000-row SELECT result limit for this
projection. A stored table may be larger than an admitted result. For `R`
returned rows, each successful nonempty pull returns at most 256 of them
and observes an independent 2 MiB logical payload budget. An admitted
oversized row may be returned alone. If `R = 600` and all rows are narrow,
the batches have 256, 256 and 88 rows, followed by the empty optional.
When payload is large the byte guard may cause smaller batches. A checked
transfer failure preserves the reader's current position. Already delivered
rows remain owned by the application.

A caller that releases each batch before retrieving the next keeps its
delivered resident payload within the batch bound. The completed-result
owner still accounts for the complete result, and operator-specific state
may impose additional costs. @ref book_storage and the
[paged result model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-statement-results.md)
describe the storage and ownership. SQL OFFSET and FETCH establish the
logical query window independently of a page reader's delivery batches.

In the same local experiment, the compiled `count_meter_rows` function
returned 600 in memory and file mode. An independent pull sequence delivered
256, 256 and 88 rows, followed by the empty optional. These finite observations
exercise the result ownership boundary and the row cap for narrow projections.

## 2.5 Read errors as state transitions {#book_client_errors}

`Result<T>` is `std::expected<T, Error>`. Its value alternative indicates
success, while its error alternative provides an error code, diagnostic and
a zero-based byte position when the operation reports one. Applications
should base program decisions on the code. Resource exhaustion can prevent
allocation of the error message, and standard allocation exceptions may
propagate outside documented handling boundaries.

| Error category | Observable consequence at the relevant boundary |
| --- | --- |
| `syntax`, `unsupported`, `invalid_argument`, `constraint`, `execution` | The failed statement installs no partial statement effects. Earlier accepted private statements remain available. |
| `limit` | A checked resource or work boundary was reached. For explicit commit preparation rejection, the existing private context is eligible for retry or rollback under the contract. |
| `busy` | File ownership or bounded operation admission could not be obtained. The relevant operation's state transition determines the retry. |
| `cancelled`, `timed_out` | A SELECT using `query_with_admission` stopped at a checked boundary. A fresh request can see a later snapshot. |
| `closed` | The required handle or transaction is inactive. |
| `conflict` | A conflicting commit closes its transaction. A new attempt needs a new transaction and fresh reads. An occupied backup destination requires a fresh path. |
| `io`, `corruption` | A storage operation or checked storage invariant failed. The stage and operation determine whether a prior commit is still definite. |
| `indeterminate` | Release a poisoned owner and its retained transactions, reopen and reconcile before retrying. An uncertain backup installation requires isolating and verifying the target pair. |

By default the last withdrawal check precedes evaluation. With
`ReadAdmission::check_execution` enabled, a guarded call also checks while
waiting for initial shared file access, after each 8,192 completed cooperation
steps on file scans and before successful delivery on either backend.
An earlier statement error stands. A pending stop takes precedence over
simultaneous expiry. Native I/O can delay observation beyond the deadline.
See the [withdrawal model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/bounded-read-withdrawal.md).

The CLI remembers errors using the Boolean equation `failed' = failed OR
command_failed` for continuing commands. It checks stdout after each dispatch,
returns status 2 for invalid invocation, status 1 for reported failure and 0
on a successful session. Its active transaction is rolled back on quit or EOF
if the caller did not close it, and that session returns status 1. File
redirection retains string bytes and TSV separators. Terminal presentation
escapes control bytes and malformed UTF-8.
A lost output channel can follow a successful implicit commit. An application
that handles a retry must reconcile the acknowledged durable state where
the outcome requires it.

See @ref api_database "the database API", @ref api_values "the value and error API" and
[CLI state model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/cli-session.md)
for full contracts. @ref book_sql "Chapter 3" explains how the SQL
operator and its outcome are computed.
