# SQL conformance and determinism contract

**Status** SQL:2023 is the selected conformance target. Core qualification
remains open. [ADR 0002](../adr/0002-sql-standard-determinism.md)
records the decision and [client semantics v1](client-semantics-v1.md)
specifies the executable subset and native API.

The C++ API provides [reusable syntax](models/explicit-sql-preparation.md)
and [bound SELECT inspection](models/native-select-explanation.md).
These calls establish no grammar coverage for SQL PREPARE, EXECUTE or EXPLAIN.

## Baseline and authority

The selected published edition is ISO/IEC 9075:2023 (SQL:2023), with published
corrigenda for the adopted parts. Record each part and corrigendum separately.
Later committee drafts must not silently become requirements. Baseline updates
need an ADR, a compatibility review and an affected-test campaign.

SQL/Framework (part 1), SQL/Foundation (part 2) and SQL/Schemata (part 11) are the
initial conformance authorities. The objective is full Core coverage before
claiming Core conformance, with optional features and additional parts enumerated
explicitly. C++23 is the implementation language; it does not require adopting
every optional language-binding part of the SQL family. Unimplemented features
remain unimplemented even when the grammar recognizes their syntax.

Every conformance row must record:

- The normative part, edition, corrigendum, clause and actual ISO feature ID.
- Whether the feature is mandatory Core, optional or an implementation choice.
- Syntax, binding/type rules, execution behavior and diagnostics.
- Implementation, positive/negative/boundary tests, retained evidence and residual risk.
- The exact status and any intentionally unsupported scope.

The initial work list below is a decomposition plan. It is not a substitute for
the normative feature taxonomy and makes no verified clause-level claim.

| Work package | Required review and proof | Current position |
| --- | --- | --- |
| Lexical rules and identifiers | Keywords, quoted names, folding, Unicode and character repertoire | Prototype rules need normative audit |
| Exact and approximate values | Precision/scale, conversions, rounding, overflow and exceptional values | DECIMAL through 18 digits supports exact casts, comparisons, signed arithmetic, SUM and explicit ROUND under the bounded scale rules |
| Temporal values | Calendar bounds, time resolution, timezone semantics and conversions | DATE, civil and zoned TIME and TIMESTAMP, and both interval families support exact precision constraints and bounded arithmetic |
| Character values | Character lengths, padding, comparison and versioned collations | Current VARCHAR byte limits need normative audit |
| Expressions and predicates | NULL, three-valued logic, type inference and defined evaluation semantics | Typed arithmetic, scalar CASE, scalar and row comparison, IN value lists and BETWEEN, row NULL tests, null-safe comparison, Boolean tests, temporal OVERLAPS, character LIKE and bounded SIMILAR TO with ESCAPE, strict JSON member/index existence and JSON syntax tests. GlifiStore extensions include quantified comparisons on enumerated arrays of scalars or rows and whole-term text search. |
| Queries | Duplicates, grouping, ordering, joins, subqueries, windows and diagnostics | Named and derived sources, lateral SELECT operands, parenthesized joined operands, inner and outer joins with ON, USING or NATURAL, cross joins and comma-separated references, uncorrelated scalar and predicate subqueries, ALL/DISTINCT, WHERE, grouping, HAVING, COUNT/SUM/MIN/MAX, inline ranking windows and ordered pagination |
| Schema and constraints | Catalog visibility, DDL, keys, constraints and information schemas | CREATE TABLE, INSERT VALUES, [INSERT SELECT](models/insert-select-snapshot.md), UPDATE and DELETE with typed values, nullability and unary or composite primary keys |
| Transactions | Isolation levels, statement/transaction outcomes and diagnostics | The native API exposes pinned snapshots, statement atomicity and checked table-level writer dependencies. Broader standard transaction syntax and Serializable qualification remain open. |
| Diagnostics | SQLSTATE, conditions, warnings and native-API mapping | [Native SQL mapping](models/sql-diagnostic-state.md) for syntax and explicit feature refusal. Broader condition coverage and warnings remain open. |
| Optional features and parts | Explicit scope, dependencies and independent acceptance | Selection and normative inventory pending |

The full normative text is required for clause-level implementation and review.
Catalogue entries, previews and grammar artifacts establish provenance and scope;
they do not replace its syntax rules, access rules, general rules and conformance
requirements. Access and review of that complete text remain open work.
The GlifiStore expression profile includes `ROUND(value[, scale])`,
direct subtraction of same-type datetimes and `AT TIME ZONE 'name'` for
timestamp conversion. Named rules follow the native macOS rule version.
[Scalar evaluation model](models/sql-scalar-completion.md)
[Temporal operations model](models/temporal-operations.md)

## Executable relational profile

| Area | Admitted behavior and verification boundary |
| --- | --- |
| JOIN surface | INNER, LEFT, RIGHT, FULL, CROSS, NATURAL and comma products operate on named, derived or parenthesized sources. ON uses three-valued predicates. USING and NATURAL use typed equality and expose merged keys. Duplicates retain their multiplicity and preserved unmatched rows are NULL-extended. [Binding and result rules](models/relational-joins.md) |
| Lateral SELECT | A FROM operand marked LATERAL can capture columns supplied by prior operands. The engine executes a dependent operand for each supplying row. LEFT retains an unmatched supplying row. RIGHT and FULL reject a dependency on their own left operand. [Capture and dependency rules](models/sql-lateral.md) |
| Expression subqueries | Scalar, EXISTS and membership subqueries bind independently. A scalar subquery returns NULL for zero rows and rejects multiple rows. Membership accounts for empty inputs, matches and NULLs. A statement shares bounds across derived and expression SELECTs. [Subquery rules](models/sql-subqueries.md) |
| Grouping, window and result order | GROUP BY and HAVING use checked group keys and COUNT, SUM, MIN and MAX. Inline ROW_NUMBER, RANK and DENSE_RANK use their window order. Final ORDER BY and OFFSET/FETCH control delivery. Use a distinguishing final key when ties must have a defined sequence. [SELECT contract](client-semantics-v1.md#sql-subset) |
| V3 execution | File-backed SELECTs use a pinned epoch and any transaction-private sources. Scalar cursors and eligible index paths read checked pages. Relational operators can page private intermediates while applying the same SQL limits and ordered diagnostics. The owning and page-result APIs expose completed statement results. [V3 query execution](client-semantics-v1.md#v3-select-execution) · [Paged JOIN model](models/v3-paged-joins.md) |

The [verification matrix](../development/sql-logic-testing.md#implemented-sql-verification-matrix)
links parser checks, native result and rejection tests, property cases and
the shared SQL logic corpus. It provides executable witnesses for these
forms. Clause-level review still requires the normative rules and the
specific Core or optional feature classification.

## Coverage increments

The bounded SQL surface is defined by the
[client contract](client-semantics-v1.md) and tested with the
[SQL logic corpus](../../tests/sql_logic/README.md). The
[implemented SQL verification matrix](../development/sql-logic-testing.md#implemented-sql-verification-matrix)
maps the current surface to native, property and differential witnesses.

| Planned increment | Execution dependency and acceptance witness |
| --- | --- |
| Scalar and grouped expressions | Extend CASE result coercion, add null-handling functions and aggregate variants with explicit type, NULL and overflow rules. Check typed results and evaluation bounds before using any expression to prune I/O or rows. |
| Relational sources and joins | Extend the bounded table-primary profile to optional partitioned joins and additional sources such as UNNEST and JSON_TABLE. Review clause-level scope for the admitted lateral SELECT profile. |
| Query composition | [Single-use WITH](models/single-use-common-table.md) and [binary UNION ALL](models/union-all-evaluation.md) are admitted. Extend to VALUES, further set operations and recursive and reusable CTEs. Specify correlated expression subqueries. Extend query-fed INSERT beyond the materialized result limits. Establish type compatibility, correlation scope, duplicate semantics and transactional rejection. |
| Broader schema and analytics | Define catalog, constraint and recovery contracts for DDL changes, then cover window frames, richer grouping and aggregate filters. Exercise stable order, empty partitions and checked work and output in every execution mode. |
| Core qualification | Map verified syntax and runtime semantics to the selected clauses, Core feature IDs and corrigenda. Track the independent diagnostic, schema and transaction obligations. |

## Official syntax and generated code

The official source is [SQL/Foundation BNF XML](../../grammar/iso/sql-foundation-2023.bnf.xml),
with [pinned provenance](../../grammar/iso/manifest.json). Upstream bytes are kept
verbatim. No network download may silently replace them during a normal build.
The source audit checks structure and inventories definitions, references and
markers that require additional rules. The source importer also emits a
versioned, ordered structural IR with byte spans into the exact XML. Both
outputs are reproduced across independent input and output paths. The IR
keeps repetition, terminal and unresolved-rule markers available for later
lowering. [Structural IR model](models/official-grammar-ir.md)

The intended generation path is:

```text
Pinned ISO BNF XML + reviewed corrigendum mapping
                    |
            bounded C++23 import
                    |
      normalized grammar IR + provenance
                    |
      deterministic C++23 generation
                    |
       lexer / parser / AST interfaces
                    |
      binding and execution contracts
```

Each later transformation must account for the structural IR, report unsupported
constructs and conflicts, and retain a source-to-generated mapping. Independent
equivalence tests must cover those transformations.

`grammar/sql.ebnf` currently defines the separately generated local subset used
alongside the handwritten runtime parser. Official grammar lowering, independent
parser equivalence, parser/AST generation and semantic implementation remain open.
The artifact's application of the 2026 corrections is unverified.

## Standard mode and extensions

The target default mode follows the selected SQL standard. Canonical examples use
standard forms such as `<>`, `DOUBLE PRECISION`, `VARCHAR` and `FETCH FIRST`.
Classify convenience aliases against the normative clauses rather than assuming
that another engine's accepted syntax is standard SQL.

Physical `STORAGE ROW|COLUMN|HYBRID|AUTO` controls are a GlifiStore extension.
They must be isolated from the strict grammar and enabled through an explicit,
versioned extension mode or native API. Audit current `TEXT`, `BOOL`, `DOUBLE`,
`!=`, identifier folding and byte-counted VARCHAR behavior before deciding their
strict-mode acceptance. This target does not remove or reinterpret them today.

Unsupported standard features and syntax errors need distinct, specified
diagnostics. Extend the typed SQLSTATE projection to additional checked conditions and
do not derive a stable machine contract from human-readable messages.

## Reproducible generation and builds

For each claimed reproducible artifact, fix source bytes, generator version,
compiler and standard-library versions, macOS SDK, flags and relevant environment.
Control enumeration order, locale, timestamps, paths and entropy in generated
outputs. Repeat generation in independent directories and compare exact bytes and
cryptographic hashes. Apply the same discipline to grammar inventories and tables.

Define the reproducible artifact set explicitly. Generated sources and unsigned
libraries can have different requirements from signatures, logs or package metadata.
A reproducible build claim covers only the tested environment and artifact set;
it is not a promise of identical output from arbitrary compilers or hardware.

## Deterministic verification

Implement the test harness and owned generation tools in C++23. Give test subjects
controlled providers for clock, entropy, file I/O and scheduling. Persist concrete
input cases and event traces, not just a seed: replay must remain possible after a
generator changes. Record the PRNG algorithm/version when generated cases are used.

For concurrency and persistence, enumerate state transitions and interleavings
within declared bounds. Inject short I/O, sync errors, disk-full conditions,
allocation failure and crash/restart at specified operations. Check visible and
durable state against a simple independent model. Retain the explored bounds,
invariants, counterexamples and replay commands. Model coverage does not replace
native platform fault tests or prove cases outside the model.

Expected SQL results must be derived from reviewed semantic requirements. Compare
optimized/scalar/vector execution against an independently implemented reference
path. A shared generator must not be the sole oracle for both an implementation
and its tests. Differential tests with other DBMSs are additional evidence; their
dialects and defects do not override ISO semantics.

## Behavioral guarantees and explicit freedoms

| Area | Contract to establish |
| --- | --- |
| Exact numerics | Decimal precision, scale, rounding and overflow are explicit; money examples use exact arithmetic |
| Approximate numerics | Specify reduction order or another reproducible algorithm and its platform scope before bitwise equality claims |
| Row order | Compare unordered results as multisets preserving duplicates; require a total ORDER BY when sequence identity matters |
| Concurrency | Guarantee the selected isolation/outcome rules; replay schedules for tests without promising the same winner in uncontrolled runs |
| Time and collations | Pin semantic versions and timezone/clock behavior; no hidden dependence on the user's locale |
| Persistence | State acknowledgement boundaries and fault assumptions; preserve explicit indeterminate outcomes |
| File bytes | Distinguish logical equivalence from byte identity; production database/WAL identities may use entropy |

The current DOUBLE accumulator, storage identity generation and runtime scheduler
have not been qualified for universal bitwise reproducibility. Tests can inject
controlled identities without weakening production identity checks. Serializable
behavior must be implemented and verified separately from Snapshot Isolation.

An assurance claim must state its assumptions, configuration, model bounds,
evidence and remaining risks. Absolute correctness for every program, environment
and arbitrary hardware failure is not an acceptance claim. The supported goal is
precise, strong contracts with reproducible and independently reviewable evidence.
