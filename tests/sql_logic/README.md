# Bounded SQL logic corpus

This corpus accompanies the native C++23 SQL logic runner. It is a selected
verification workload for the currently implemented GlifiStore subset, not the
complete upstream test suite or an SQL conformance claim.

The pre-implementation contract and review are recorded in
[the SQL logic verification model](../../docs/spec/models/sql-logic-tests.md).
The corpus approach was reviewed before conversion: each script has an independent
database, bounded literal fixtures, explicit expected values and no implicit skip
directives. A failed fixture or an unsupported statement fails its campaign.

## Imported public-domain cases

The upstream source directory retains four exact Tcl files pinned to commit
`07f635167a3e12d3ccc7de07e9c1f669e07deef1`, totaling 93,356 bytes.
Each file retains its original author's public-domain dedication. The machine-readable
[provenance manifest](manifest.json) records origin, revision, hashes and licenses.
These sources provide provenance; the GlifiStore build does not execute Tcl.

| Case group under `common/` | Source and selected behavior |
| --- | --- |
| Expressions | `expr.test`: 47 selected arithmetic, comparison, Boolean-expression and 64-bit value cases |
| Selection | `select1.test`: projections, aggregate arguments, filters, binding failures and supported ordering |
| Sorted selection | `select2.test`: ten isolated sorted inner queries over the exact 31-row fixture |
| NULL behavior | `null.test`: predicates, COUNT/SUM, empty selections and duplicate NULL-bearing rows |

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
the reference engine supplies additional independent verification of the common
semantics.

`common/select-expressions.slt` checks SELECT quantifiers, grouping and
HAVING, MIN/MAX, inclusive and negated scalar BETWEEN, and null-safe and
Boolean comparisons. Expected values include duplicate and NULL rows.

`common/conditional-relations.slt` checks searched and simple CASE, IN
value lists, LIKE with ESCAPE and qualified single-table queries. A combined
query covers these features with GROUP BY and HAVING.

`common/mutation-predicates.slt` combines column-list insertion, CASE and
simultaneous assignment, multi-row constraint rollback, NULL-aware deletion,
qualified ordering and grouped predicates. LIKE checks include multibyte Unicode
characters and escaped wildcards. The fixture checks rows after failed writes,
parenthesized predicate comparisons and contextual `at` as a CASE operand.

`glifistore/contracts.slt` separately tests project contracts that differ from
the reference engine or use GlifiStore extensions: strict types, bounded VARCHAR,
BOOLEAN predicates, checked arithmetic errors, deferred features, result windows and
storage intent. Run this file only with the GlifiStore engine. Storage intent
tests do not establish a physical storage optimization.

`glifistore/exact-scalars-windows.slt` checks exact decimal arithmetic and
aggregates, calendar and clock arithmetic, normalized zoned timestamps,
interval arithmetic, three-valued predicates and grouped or distinct result
windows. It checks the stored rows after rejected decimal scale and clock
precision changes. It also distinguishes ordered window evaluation from the
unordered SELECT ALL offset rule.

`common/advanced-relations.slt` checks ranking after a join and membership
filter, peers, outer-join grouped counts, scalar empty results and three-valued
subquery membership. The common runner executes the same SQL and compares each
engine against the fixture's explicit expected rows.

`common/relational-joins.slt` checks all five join operators, ON conditions,
USING and NATURAL keys, nullable merged values, qualified originals and
grouped counts. It includes parenthesized joins, comma sources and a derived
operand. The companion `glifistore/relational-join-errors.slt` checks join
operand scope, ambiguous and incompatible keys, malformed join specifications,
binding on empty input, evaluation errors and zero FETCH. The native
[relational tests](../relational_integration_tests.cpp) check exact output
labels and ordinals, USING aliases and derived column aliases.

The corpus currently contains **417 records, including 242 query assertions**.
Of these, 161 records and 93 queries are converted from selected external cases.
The remaining 256 records and 149 queries are original project cases. Counts
include explicit fixture statements.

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

The complete upstream Tcl harness, original SLT C runner and proprietary external
test harnesses are not imported. Source selection excludes reference-specific
coercion, numeric truth conversions, rowid behavior, unsupported functions, joins, subqueries, indexes,
DDL extensions, VFS internals, Tcl callbacks and performance expectations. Exact
scope is recorded in the manifest. SQL logic tests do not verify concurrent
writers, WAL/recovery, fault I/O, durability, performance or certification.
