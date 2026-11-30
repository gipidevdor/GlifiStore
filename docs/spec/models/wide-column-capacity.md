# Wide-column capacity admission

- Status: prior capacity contract and wide SELECT lookup extension reviewed before
  their respective implementation changes on 2026-11-29;
  [scoped local evidence](../../../engineering/evidence/reference-baseline-local-2026-11-29/README.md)
  records the implemented schema/sparse-row bounds.
- Requirements: GFS-REFERENCE-WIDE-001, GFS-SQL-001, GFS-STORAGE-001, GFS-MODEL-001.
- Decision: [ADR 0011](../../adr/0011-wide-column-capacity.md).
- Implementation authority: `src/core/state.hpp`, `src/parser/parser.cpp`, existing
  execution/codec column guards and the focused `tests/capacity_tests.cpp` witness.

This model refines the [frontend/codec model](frontend-tooling.md) and
[catalog allocation bounds](catalog-codec-bounds.md). It increases one admitted
dimension to 10,000 columns: five times the reference profile's default of 2,000.
The reference profile's configurable maximum is 32,767; this change does not reach
that maximum or establish general capacity parity.

## State, modes and ownership

`M=(Q,D,Sigma,->,Q0,Inv,Out)` has
`Q={input,parsed,candidate,validated,committed,reopened,rejected}` and
`Q0={input}`. `D` contains the immutable input SQL or catalog payload, parsed
schema, privately owned candidate catalog, table width, logical row count,
global cell count and encoded extent. Modes are SQL creation, SQL selection,
catalog encode/decode, memory database and file database. Modes do not change
inside a call. The current transaction and database retain the same lifetime,
thread-confinement and commit authority as the engine model.

The only new admission constant is `Cmax=10000`. The existing global ceilings
remain 128 tables, 100,000 base-plus-delta rows per table, 1,000,000 cells across
all tables, 1 MiB per text value and 64 MiB per serialized catalog. Existing SQL
input, token, expression-node, recursion and execution-work guards remain active.

## Guarded transitions

| State / event | Guard, action and outcome |
| --- | --- |
| `input`, CREATE parse | Admit one through 10,000 named columns when all existing SQL/type/constraint checks succeed. Reject the 10,001st definition with `limit` before a candidate is published. |
| `parsed -> candidate`, CREATE execution | Require a nonempty schema with width at most `Cmax`, unique names and existing primary-key/storage rules. Preserve unrelated catalog entries and previous successful transaction statements on checked rejection. |
| `candidate -> validated` | Apply the unchanged complete catalog validation, including global cells and encoded extent. A 10,000-column table can contain at most 100 rows when it alone uses the global cell allowance; byte limits or other tables may reduce that bound. |
| `validated -> committed` | Follow the existing single authority and commit protocol. This capacity change adds no I/O operation, synchronization order or publication boundary. |
| `input`, SELECT binding | Count at most `Cmax` projections before expanding `*` into schema ordinals under the [shape model](sql-shape-admission.md). Admit at most `Cmax` ORDER BY keys. Parser expression-node limits still apply to explicitly spelled expressions. |
| `input`, encode/decode | Use the same GSCAT001 fields and explicit little-endian byte layout. Schema admission now permits at most `Cmax` columns. Preserve remaining span, tag, type, row, cell, key and extent checks. An oversized stored schema follows the existing `corruption` rejection. |
| `committed -> reopened` | Reopen through the existing active snapshot container and decode the same wide schema and values. Old narrow schemas remain accepted. |
| Checked rejection | Discard private parse/candidate/output state, preserve the previously visible catalog and report the existing error class. Allocation failure handling remains within the existing API contract; no additional no-throw guarantee is introduced. |

## Invariants and refinement

- **WIDE-01:** every accepted table has `1 <= columns <= Cmax`. Every materialized
  row has exactly that many value slots; NULL slots count toward the global budget.
- **WIDE-02:** `sum(table_rows * table_columns) <= 1000000` still holds for an
  accepted catalog. Division-based admission and checked extent accounting remain
  authoritative; wider schemas do not increase aggregate data capacity.
- **WIDE-03:** old admitted schemas encode to identical bytes. New wider schemas
  use existing four-byte counts with no field, tag or endian change. Old readers
  with the 256-column ceiling reject such files; downgrade compatibility is not
  promised. The compatibility decision is explicit in ADR 0011.
- **WIDE-04:** an oversized CREATE or ORDER BY operation cannot expose partial
  schema, rows or result data. Existing candidate ownership provides statement
  atomicity; the capacity check does not mutate the committed generation.
- **WIDE-05:** a validated schema's minimum encoded row width `w` is in
  `[1,90000]`, since each of at most 10,000 nonnullable cells needs at most nine
  minimum bytes. Existing subtraction/division guards remain valid.

Refinement substitutes the admitted constant in the existing parser, table,
projection, ordering and codec transitions. The additional SELECT lookup
refinement below prevents a schema scan for every evaluated cell on the newly
admitted wide-schema domain.
The old accepted input subset retains value semantics and canonical bytes; the
new accepted subset needs the dedicated boundary and reopen witnesses below.

## INSERT shape before value ownership [I]

In both the ordinary insert path and preparation of a bounded append, existing
parameter value checks and target-column resolution precede row ownership.
Check the submitted row count against the per-table row bound. For positive
schema width `C`, divide the cell budget by `C`. Check the previous row count
against that quotient before subtracting it and admitting the submitted rows.
Every omitted column still counts one NULL slot. A planned append that
declines this shape reaches the ordinary path and the same check.

An over-budget table now reports the existing `limit` outcome before VALUES
row-shape checks, expression evaluation or materialization. Unknown or repeated
target columns retain their earlier errors. An admitted shape preserves VALUES
order, expression diagnostics, constraints and ownership. Later whole-catalog
validation continues to account for the cells of other tables and the encoded
extent. Neither the per-table nor global ceiling changes.

Witness a sparse statement whose full width exceeds the limit, including an
expression error in its first source row and a working transaction on which
append declines. Verify that an admitted expression still reports its own
error and that the transaction can submit a corrected insert and commit.
Use a bounded existing table and exercise the limit through statement shape.

## Wide SELECT column lookup: prior contract

For a SELECT on more than 256 table columns with an explicit projection, WHERE
or GROUP BY, the caller builds one private `ColumnBindings` ordered map from a
borrowed `string_view` of each schema name to its column ordinal. The retained
table/catalog owns every referenced string for the entire query. The map, parsed
expressions, star ordinals and all `Evaluation` contexts remain inside that call. The map is
never stored in an AST, table, transaction, persisted bytes or worker callback.
The table schema stays unchanged while this map exists. Its only use is exact
name-to-ordinal resolution on the caller thread after any input-copy batch joins.

Extend SELECT states with `prepare_names -> bind -> evaluate -> discard_names`.
`prepare_names` is entered only for the width and clauses stated above. Other
SELECTs use linear resolution when a schema name is needed and allocate no map nodes.
Map construction admits at most 10,000 entries. In `bind`, every column expression
and GROUP BY name uses the map to obtain the same first matching ordinal as the
reference schema scan, or emits the same unknown-column error. During `evaluate`,
the column leaf resolves its name through that retained map; aggregate member
contexts carry the same borrowed map pointer as their parent. An exact comparator
preserves case-sensitive quoted identifiers and the parser's prior unquoted
folding. ORDER BY alias/name resolution remains the separate projection-name rule.

- **WIDE-06:** the borrowed names and returned ordinals refer only to the retained
  SELECT table. Validated schema names are unique, and every found ordinal remains
  less than the schema width throughout evaluation. No context outlives the map.
- **WIDE-07:** table width selects a lookup representation, not a SQL mode. Map
  resolution preserves the reference column type, value, missing-name error and
  binding order. Existing expression/work charges, aggregate reduction order,
  result ownership, NULL behavior and projection/WHERE/group semantics remain
  unchanged. Resource failures can differ because a newly wide query allocates
  the bounded private map; it is destroyed on every return or exception path.

The implementation correspondence is the borrowed lookup pointer carried by
SELECT's private binding and `Evaluation` contexts, including recursive aggregate
members. UPDATE, DELETE and INSERT keep their existing lookup path. The map does
not claim prepared statements, a persistent index or an accelerated narrow-query
default. Test the new wide path against explicit expected rows for WHERE, aliases,
GROUP BY, aggregate children, quoted names and unknown-column rejection, while
ordinary narrow-schema tests retain coverage of the reference path.

## Progress and resource limits

For newly wide SELECTs, preparing the map uses `O(C log C)` name comparisons and
each subsequent table-column lookup uses `O(log C)` comparisons, replacing a
linear schema scan per evaluated cell. String comparison still depends on name
length. ORDER BY's projection-name binding can still be quadratic in projected
width; UPDATE and DELETE retain their existing per-cell lookup cost. This
milestone supplies checked schema/sparse-row capacity, not complete explicit
10,000-expression or all-NOT-NULL row insertion support, nor a measured speed
claim. Existing input/token/node/work guards and native test timeout remain
separate controls. No bound on elapsed CPU time follows from the work counter.
Memory admission still depends on allocations and full-catalog ownership; 64 MiB
serialized size is not a process-RAM cap.

## Verification obligations

The focused native suite must exercise exactly 10,000 CREATE columns, rejection
of 10,001 without catalog mutation, sparse typed insertion into a wide row,
individual and star projection, exact and excess ORDER BY key counts, direct
catalog codec roundtrip, persistent close/reopen, and an existing narrow schema.
Exercise the CREATE boundary in both memory and file modes. Sparse-row checks
must prove both expected distinct primary keys occur, rather than allowing two
copies of one expected row.
Use one or a few bounded synthetic rows; do not create a maximum-cell database.
Retain native sanitizer/build results and source identity before describing the
new bound as locally verified. This model is not a formal proof or a performance,
complete capacity parity, durability or certification claim.
