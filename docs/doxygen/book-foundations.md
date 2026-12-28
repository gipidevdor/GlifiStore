# Chapter 1. Architectural foundations {#book_foundations}

@ref book_contents "Book contents" · @ref book_client "Chapter 2 →"

@tableofcontents

## 1.1 From a relation to a running database {#book_foundations_relation}

A relational system presents data as typed logical rows, while a storage
system must encode, locate and preserve those rows as they change. Transaction
management determines when a new logical state becomes visible. GlifiStore
combines these responsibilities in an embedded C++23 library. Its CLI and
embedding applications invoke the same engine directly within their respective
processes.

For a table with schema `S = (c1, ..., ck)`, let the domain of column `ci`
be `Di`, augmented by NULL exactly when the column admits NULL. A logical row
belongs to `D1 × ... × Dk`. The engine represents the live rows of a table as
a finite sequence associated with a schema, key constraints and storage
intent. SQL relations can contain duplicate tuples. Constraints, DISTINCT,
grouping and ORDER BY introduce additional semantic requirements.
@ref book_sql "Chapter 3" formalizes these requirements and establishes the conditions
under which a physical strategy may replace an ordinary traversal.

Let `C_g` denote the catalog at committed generation `g`. It associates table
names with their schemas, revisions and row owners. For a memory database
these are immutable shared catalog objects. For a durable database the
generation owns a checked V3 root epoch whose descendants represent the
catalog. Every statement resolves its names against one such view, optionally
overlaid with the invoking transaction's prior private writes.

The schema, stable row identities and snapshot visibility connect transactional
and analytical processing. Column-oriented storage can reduce the cost of
aggregation without altering the logical table. Recent inserts and replacements
enter the row delta. Explicit consolidation prepares a successor layout, which
is subsequently published through the same commit authority.

@image html book-layout.svg "Figure 1.1. Two physical layouts represent the same ordered logical rows. A retained old generation continues to own the bytes that it can read."

[Open Figure 1.1 at full size](book-layout.svg)

### A first example of layout independence

Consider a table with a unique, nonnullable BIGINT key and a nullable
BIGINT measurement.

```sql
CREATE TABLE meter (id BIGINT PRIMARY KEY, reading BIGINT) STORAGE HYBRID;
INSERT INTO meter VALUES (1, 42), (2, NULL), (3, 58);
SELECT COUNT(*), COUNT(reading), SUM(reading) FROM meter;
```

Of the three rows, two have non-NULL measurements. COUNT(*) is 3,
COUNT(reading) is 2, and SUM(reading) is 100. In a row-oriented layout, the
cells of a row reside together. In a conceptual column-oriented layout, the
three values of `reading` share a column owner with their validity information.
Both representations must yield the three aggregates under the admitted
integer and NULL rules. GlifiStore's durable native column segments admit
specific BIGINT schemas, while the consolidated prefix of other schemas may
continue to reside in typed records.
For successful evaluation under the same admitted logical contract, the
typed values, multiplicity and specified ORDER BY order remain equivalent
across physical representations. Reached storage failures have their own
checked outcomes, and unspecified tie order can differ.

## 1.2 Identity, visibility and the hybrid layout {#book_foundations_hybrid}

Let `B_g` and `D_g` be the portions of a logical table described by the
consolidated prefix and live delta at generation `g`. In the simple case of
no deletions or overlays, its encounter sequence is `B_g ++ D_g`, where `++`
is sequence concatenation. The empty sequence `[]` is its identity, and
`(A ++ B) ++ C = A ++ (B ++ C)` because all three subsequences retain their
internal ordinal order. In V3, a versioned directory resolves a stable RowId
to a reached row record, segment position or tombstone. An overlay replaces
the selected identity's current representation. A deleted identity produces
no live row.

Write `alpha(L)` for the abstract live sequence represented by a checked
layout `L`. Consolidation preserves the logical sequence when it introduces
no logical mutation. The required equality is

`alpha(consolidate(L)) = alpha(L)`.

For the simple concatenation model, construct a new base with `B' = B ++ D`
and an empty delta `D' = []`. By the right identity law, `B' ++ [] = B ++ D`.
It follows that every correctly resolved live row, in encounter order, is
unchanged. Extending this result to V3 entails additional obligations for
stable RowIds, matching versions, index witnesses, checksums, types and NULL
semantics. Physical reordering, overflow failures and stale witnesses also
require attention at their respective boundaries. The sequence argument
establishes the algebraic property that page construction and publication
must preserve.

An old reader holds the owner of `L_g`. Publication of `L_(g+1)` changes one
current-generation reference and preserves the reachability of `L_g` while
that old reader holds its pin. Sharing immutable schema, row-directory parts
and column blocks reduces the cost of this ownership. For V3, a qualified
page reference includes the birth generation. The same physical address at a
later incarnation is a different reference. Chapter 4 derives how that
distinction constrains reclamation.

`STORAGE ROW` excludes the table from consolidation. `STORAGE COLUMN` and
`STORAGE HYBRID` accept new rows in the delta and admit manual consolidation.
`STORAGE AUTO` is reserved and rejected. All admitted storage intents use the
same catalog, write authority and SQL engine.

## 1.3 A database operation as a guarded state transition {#book_foundations_transitions}

The project's [operational model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/operational-model-v1.md)
describes components as labeled transition systems. For component `c`,
write `M_c = (Q, D, E, T, Init, Inv, Out)`.

| Symbol | Interpretation |
| --- | --- |
| Q | Control states such as admitted, prepared, published, rejected. |
| D | Concrete data, owners, extents, identities, counters and resources. |
| E | Calls, completion signals, failures and environmental events. |
| T | Guarded transitions carrying actions and outcomes. |
| Init | Predicate over admissible initial state and mode. |
| Inv | Invariants at the declared boundaries. |
| Out | Success values, recoverable failures and other specified outcomes. |

Memory and file operation are modes. A fixed mode constrains the transitions
available to an owner. For example, a file transaction requires a valid
epoch and checked persistence before publishing. A memory transaction has
the same SQL visibility rules with no durable I/O.

Suppose `Init(s0)` implies `Inv(s0)` and every admitted transition `s → s'`
preserves `Inv`, so that `Inv(s) ∧ guard(s,e) ⇒ Inv(s')`. By induction over the length
of a finite trace, the invariant holds at every reached stable boundary. The
base case follows from `Init`. The induction step applies the transition
hypothesis to the next admitted event. This mathematical argument reduces a
global safety property to initialization and preservation obligations. Each
actual transition still needs a refinement argument, including unsuccessful
transitions, allocation failures, concurrent schedules and I/O cuts.

@image html book-transitions.svg "Figure 1.2. Guarded transitions and their outcomes. Rejected preparation has a specified successor state. A persistence failure after WAL arm requires reconciliation."

[Open Figure 1.2 at full size](book-transitions.svg)

## 1.4 Composition and the observable contract {#book_foundations_composition}

An ordinary SQL implementation is a logical reference for each admitted
physical specialization. Let `alpha` map concrete state into its logical
representation, `F` specify an operation and `S` implement a particular
strategy. On success the reference condition is

`alpha(S(x)) = F(alpha(x))`.

For a statement with errors, consider the ordered observation trace `obs(x)`
of settled work, first checked error, output, and successor-state effects.
The concrete strategy must preserve the corresponding trace at the component
boundary, including the owner that makes any returned borrow live. The
application may observe a `limit` failure before a later arithmetic error.
An optimization that jumps directly to the later row can produce an incorrect
diagnostic even when the successful outputs of both routes agree.

Consider two disjoint writes `A` and `B` to different table names, modeled as
overrides of a finite map. Then `(C ⊕ A) ⊕ B = (C ⊕ B) ⊕ A` as maps because
every name belongs to at most one override. The database can merge disjoint
writers only when their observations of table existence and revisions remain
valid and the global resource guards admit the composed candidate. Each
successful commit still has a distinct generation and acknowledged order.
An observer of a table changed by the other writer can invalidate that
commutation argument. @ref book_verification "Chapter 5" develops the concurrent schedule
and proof obligations.

The [system algebra model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/system-algebra.md)
extends this method to parsing, scalar operators, ordered folds, storage
codecs, worker acknowledgment, publication and native specialization.

## 1.5 Resource limits and lower bounds {#book_foundations_resources}

Capacity planning separates logical values, concrete representation,
physical I/O and required output. Let `n` be the number of input rows, `k`
their width in cells, `m` the number of returned rows, `q` the returned
columns, `B` the occupied payload bytes and `P` the number of pages reached.
Assume for this example fixed-size cells and no pre-existing witness.

- A scan of one unconstrained column that can influence an exact result
  requires Omega(n) cell inspections. If an algorithm skipped a cell, two
  admissible inputs differing only at that cell could give different results
  while remaining indistinguishable to the algorithm.
- Materializing `m` rows of `q` cells requires Omega(mq) fixed-width output
  work and space for an owning result, even if a key index finds the first
  matching row quickly. For variable-width cells, add the returned byte count.
- A full decode of `P` 16 KiB reached pages reads their bytes and performs the
  required envelope and role checks. A checked retained proof can reduce
  subsequent physical reads. Its creation, extent, lifetime and logical work
  accounting belong to the cost model.
- A sorted dense range can seek to its first ordinal and enumerate only the
  window. A dense identity proof can supply a direct offset. An ordinary
  comparison-based contiguous range can use logarithmic endpoint searches,
  followed by output. Preparation of order, index maintenance, cold open and
  failed speculative admission have separate costs.

The lower bounds motivate optimizations that exploit established facts about
the input and avoid allocations or scans whose observations can be supplied
by a checked witness. Each specialization has a bounded admission predicate.
Inputs outside that predicate retain the checked ordinary route.

The current SQL envelope imposes independent limits, including 1,000,000
stored rows per table, 30,000,000 catalog cells, and 320 MiB logical catalog
bytes. A 10,000-column table reaches the cell bound at 3,000 rows, before
considering the byte cap and remaining tables. Evaluating a one-million-row,
30-column nonnullable BIGINT table entails 30,000,000 logical cells. At eight
bytes per BIGINT the raw value payload alone is 240,000,000 bytes, about
228.88 MiB, before logical metadata and concrete overhead. Compact row
encodings and column blocks can change the physical byte extent considerably.
SQL work, result bytes, per-value limits, pager extent and WAL budgets are
distinct guards. Their authoritative definitions are in the
[client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md)
and [capacity profile](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/capacity-performance-targets.md).

The [capacity evidence](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-sql-capacity-local-2026-12-11/README.md)
records an actual single-file test at the row and cell limits, including its
environment and result checks. Chapter 5 explains the later paired native
campaigns and how to interpret measured latency, memory and I/O independently.

## 1.6 Responsibility map {#book_foundations_map}

| Architectural boundary | Source owner | Specification or reference |
| --- | --- | --- |
| SQL syntax and typed values | `src/lexer/`, `src/parser/`, `src/types/` | @ref book_sql |
| Calls, transactions, catalog generation | `src/core/database.cpp`, `src/core/state.hpp` | @ref book_client and @ref runtime_architecture |
| Checked relational and mutation evaluation | `src/execution/`, `src/catalog/` | @ref book_sql |
| Durable pages, codecs, WAL and recovery | `src/storage/paged/`, `src/storage/column/`, `src/platform/` | @ref book_storage |
| Publication, batch execution, Apple kernels | `include/glifistore/concurrency/`, `src/concurrency/`, `src/platform/` | @ref book_verification |
| Grammar, package, tests, assurance | `tools/`, `grammar/`, `cmake/`, `tests/`, `engineering/` | @ref book_tooling |

Continue with @ref book_client to observe the model through the public API.
