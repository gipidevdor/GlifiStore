# Bounded SQL logic corpus

This corpus accompanies the native C++23 SQL logic runner. It is a selected
verification workload for the currently implemented GlifiStore subset, not the
complete SQLite test suite or an SQL conformance claim.

The pre-implementation contract and review are recorded in
[the SQL logic verification model](../../docs/spec/models/sql-logic-tests.md).
The corpus approach was reviewed before conversion: each script has an independent
database, bounded literal fixtures, explicit expected values and no implicit skip
directives. A failed fixture or an unsupported statement fails its campaign.

## Imported SQLite cases

`upstream/sqlite/` retains four exact Tcl source files from SQLite's official
[GitHub mirror](https://github.com/sqlite/sqlite), pinned to commit
`07f635167a3e12d3ccc7de07e9c1f669e07deef1`. Together they occupy 93,356 bytes.
Each retained file begins with the original author's public-domain dedication.
SQLite's [testing documentation](https://sqlite.org/testing.html#test_harnesses)
also describes the Tcl tests as public domain. These files are retained as
provenance; the GlifiStore build does not execute Tcl.

| Executable script | Source and selected behavior |
| --- | --- |
| `common/sqlite-expr.slt` | `expr.test`: 47 selected integer/real arithmetic, comparison, Boolean-expression and 64-bit value cases |
| `common/sqlite-select.slt` | `select1.test`: projections, aggregate arguments, filters, binding failures and supported ordering |
| `common/sqlite-select2.slt` | `select2.test`: ten isolated sorted inner queries over the exact 31-row fixture |
| `common/sqlite-null.slt` | `null.test`: NULL propagation in predicates, COUNT/SUM, empty selections and duplicate NULL-bearing rows |

Every converted record has a source case ID in a comment. Fixture records are
named separately. The [manifest](manifest.json) identifies source hashes,
derived hashes, record/query counts, adaptations and excluded categories.
Some cases retain a supported projection of a larger upstream result or replace
an ordinal ORDER BY key with an equivalent projected name; those changes are
explicit in the manifest. Diagnostic text and query plans are not compared.

## Original project cases

`common/glifistore-common.slt` contains original small-fixture cases under this
repository's BSD-3-Clause license. Expected results were reviewed from the fixture
rows and ordinary integer/NULL arithmetic. These exercise duplicates, empty
results and empty text, grouping, Boolean values, explicit NULL ordering,
statement atomicity, constraints and mutations. Optional execution against
SQLite supplies independent additional verification of the common semantics.

`glifistore/contracts.slt` separately tests project contracts that differ from
SQLite or use GlifiStore extensions: strict types, bounded VARCHAR, BOOLEAN
predicates, checked arithmetic errors, deferred features, result windows and
storage intent. Run this file only with the GlifiStore engine. Storage intent
tests do not establish a physical storage optimization.

The corpus currently contains **264 records, including 157 query assertions**.
Of these, 161 records and 93 queries are converted from selected SQLite cases;
103 records and 64 queries are original project cases. Counts include explicit
fixture statements. They must not be described as 264 independent upstream tests.

## Integrity and execution

Run provenance verification from the repository root:

```sh
cmake -DROOT=. -P cmake/VerifySqlLogicCorpus.cmake
```

The verifier checks source and derived file sizes/hashes and rejects additional
unmanifested executable `.slt` files. The executable corpus is intentionally small
and is never downloaded during configuration or tests. Unknown runner directives
are rejected. `rowsort` compares whole rows while preserving duplicate rows;
`nosort` cases have one result row or explicit distinguishing order keys.

The complete upstream Tcl harness, original SLT C runner, TH3 and dbsqlfuzz are
not imported. Source selection excludes SQLite-specific coercion, numeric truth
conversions, rowid behavior, unsupported functions, joins, subqueries, indexes,
DDL extensions, VFS internals, Tcl callbacks and performance expectations. Exact
scope is recorded in the manifest. SQL logic tests do not verify concurrent
writers, WAL/recovery, fault I/O, durability, performance or certification.
