# SQL frontend and verification-tool models

This document uses the modelling convention of the component-model index:

`M_c = (Q_c, D_c, Sigma_c, ->_c, Q0_c, Inv_c, Out_c)`.

An orthogonal mode `m in Modes_c` selects an operation/configuration. A transition
is a guarded relation `(q,d,m) --call/outcome--> (q',d',m')`, not an assumed total
deterministic function. `Q_c` below is a finite set of abstract control locations;
`D_c` contains strings, syntax graphs, collections, files and environment state.
Finite control does not make the whole implementation a finite-state system.
States describe existing branches/call boundaries; most are not stored C++ enums.

**[I]** marks a source-derived descriptive baseline, including its assumptions and
residual risks. It is not a proof that every C++ execution refines the abstraction.
**[P]** marks a proposed future contract, not an implemented feature. An invariant
identifier names a review/test obligation, not a model-checker result.

`ok(v)` and `err(e)` denote the alternatives of `Result<T>`. Recoverable rejections
are distinguished from an escaping C++ exception, process failure and violation of
a caller precondition. In particular, no implicit transition maps every allocation
failure to `err(limit)`: allocation/error construction paths not caught by the
actual implementation remain exceptional. These distinctions follow the
[C++23 policy](../../development/cpp23-policy.md).

## FE-LEX: SQL tokenization [I]

Authority: [`tokenize`](../../../src/lexer/lexer.cpp) and the
[borrowed-token API](../../../include/glifistore/sql/lexer.hpp).

- `Q = {start, scan, identifier, number, quoted, line_comment, block_comment,
  emit, accepted, rejected}`; `Q0 = {start}`.
- `D = (input, cursor, tokens, quote_delimiter, numeric_phase, error)`.
- `Modes = {SQL_bytes}`; `Sigma` comprises invocation, byte classification,
  delimiter/EOF observation, token emission and return. `Out` is
  `ok(vector<Token>) | err(Error)` on normal return.

| Transition | Guard and effect |
| --- | --- |
| `start -> rejected` | Input exceeds 1 MiB; return `limit`. |
| `start -> scan` | Input admitted; initialize cursor and token collection. |
| `scan -> scan` | Advance past a classified whitespace byte. The lexer recognizes ASCII space directly and uses `std::isspace(unsigned char)` for other leading bytes. On an admitted suffix, consume its [ASCII whitespace prefix](sql-whitespace-scan.md). |
| `scan -> identifier/number/quoted` | Recognized start byte; retain token-start offset. Numeric phase distinguishes integer/fraction/exponent; quoted mode distinguishes single/double quote. |
| `scan -> line_comment/block_comment -> scan` | Skip `--` through newline/EOF, or the first matching `*/`; unterminated block comment rejects. Nested-comment semantics are not implemented. |
| `identifier/number/quoted -> emit -> scan` | Complete token; append a view into input. Doubled matching quotes are consumed together. A missing exponent digit or closing quote rejects. |
| `scan -> emit -> scan` | Emit one supported symbol or supported two-byte comparison symbol; another byte rejects. |
| `scan -> rejected` | The loop-entry token cap is reached, or a lexical error occurs; retain its offset. |
| `scan -> accepted` | Cursor reaches input end; append exactly one empty end token at `input.size()`. |
| Active state with allocation failure -> rejected | Drop the private token vector and return `limit` with an empty diagnostic and no byte position. This transition covers both token storage and creation of a lexical diagnostic. |

**FE-LEX-1.** On successful return, non-end token slices are ordered,
non-overlapping borrowed subviews of the same input; the final end token has an
empty view and the input-end offset. The caller must keep input alive and stable.
**FE-LEX-2.** There are at most 65,536 non-end tokens. The separate end token may
make the returned vector size 65,537. The cap is checked before whitespace/comment
processing on each loop iteration, not only before token emission.
**FE-LEX-3.** Identifier starts and case handling are the implemented ASCII rules;
there is no general Unicode SQL lexical-conformance claim. Repeated classification
assumes the relevant C locale and input do not change concurrently.

Evidence cases: [SQL tests](../../../tests/sql_tests.cpp),
[fixed-corpus/property tests](../../../tests/property_tests.cpp) and the
[frontend fuzz harness](../../../fuzzing/sql_frontend.cpp). These exercise selected
inputs; they do not prove the invariant for all byte strings or environments.

## FE-PARSE and FE-AST: statement construction [I]

Authority: [`Parser`/`parse`](../../../src/parser/parser.cpp),
[AST definitions](../../../include/glifistore/sql/ast.hpp), and
[frontend contract](../client-semantics-v1.md).

- `Q = {tokenize, dispatch, statement_body, prefix, infix, finish,
  accepted, rejected}`; `Q0 = {tokenize}`.
- `D = (tokens, cursor, statement, expression_stack, node_count,
  expression_depth, parameter_count)`.
- `Modes = {create, insert, select, update, delete}` after dispatch.
  `Sigma` includes consume/expect token, descend/return expression, allocate node
  and complete statement. `Out = ok(Statement) | err(Error)` on normal return.

| Transition | Guard and effect |
| --- | --- |
| `tokenize -> rejected/dispatch` | Propagate lexical `err`, otherwise consume the successful token vector. |
| `dispatch -> statement_body` | Match one supported leading command; otherwise reject syntax. |
| `statement_body <-> prefix/infix` | Parse command fields and Pratt expressions. Parentheses recurse; `?` allocates the next zero-based parameter index. |
| `prefix -> infix` | Construct a literal, column, parameter, unary expression or supported aggregate-call node. |
| `infix -> prefix/infix` | Current operator binding power meets the minimum; recursively parse its right operand at `power + 1`. `IS [NOT] NULL` constructs its dedicated binary form. |
| `statement_body -> finish -> accepted` | Optionally consume one semicolon, then require the end token; return the owning statement variant. |
| `dispatch/statement_body/prefix/infix/finish -> rejected` | A `ParseFailure` is raised and caught by `parse`; return its code/message/current-token offset. |
| Active state with allocation failure -> rejected | Drop the private syntax tree and tokens. Return `limit` with an empty diagnostic and no byte position. |

**FE-PARSE-1.** Normal success consumes one statement only. The implemented
precedence is `OR < AND < comparisons/IS < +/- < */`; unary arithmetic uses a
higher threshold and `NOT` uses the comparison threshold. This specifies this
parser, not all SQL:2023 precedence/semantic requirements.
**FE-PARSE-2.** Parser node construction rejects the 8,193rd expression node.
Parser recursion and constructed expression trees each admit at most 128 levels
under the [shape admission model](sql-shape-admission.md). CREATE parsing and
execution admit at most 10,000 columns under the [wide-column model](wide-column-capacity.md).
An exceptional exit need not restore private parser counters: the parser is
discarded rather than resumed.
**FE-AST-1.** Parser-produced names and literal values own their storage; they do
not borrow the input after `parse` returns. For parser-produced expression trees,
unary/call nodes have one child, binary nodes two, and leaves none. Parameter
indices are assigned in encounter order.
**FE-AST-2.** The public representation uses mutable `shared_ptr<Expression>` and
does not enforce an immutable, acyclic, well-formed graph by its type alone.
Internal binding/evaluation assumes a parser-produced graph or an equivalent
well-formed graph, stable throughout the operation. Arbitrary cycles, null child
edges, malformed arities or concurrent external mutation are not all converted
into checked syntax errors. No parser/AST equivalence proof follows from the
presence of the grammar artifact.

### Column nullability composition [I]

After consuming a column's type, the parser tracks whether a nullability
clause has been seen and whether a primary key has been declared. An explicit
`NULL` and `PRIMARY KEY` are incompatible. The second of those clauses rejects
with `syntax`, regardless of their order, before completing a column definition.
The default nullable state can still be narrowed by `PRIMARY KEY`, and
`NOT NULL` can accompany `PRIMARY KEY` in either order. Duplicate clauses
retain their checked syntax errors. The resulting AST can therefore never
record a primary key with `nullable=true` or mask an explicit nullable clause.

### Minimum BIGINT magnitude [I]

In `prefix`, a minus token followed by a number token admits a signed boundary
mode when the number consists of zero or more leading `0` digits followed by
`9223372036854775808`. This guarded transition consumes the two tokens and
constructs one owning literal node with `INT64_MIN`. The parser identifies the
magnitude from the decimal bytes without converting it to a signed integer or
negating an out-of-range value. The ordinary unary and numeric transitions
handle every other spelling. An unsigned integer above `INT64_MAX` still rejects
with the normal syntax diagnostic, and a decimal point or exponent still takes
the DOUBLE path. Scalar prefix tests cover equivalent signed spellings, adjacent
out-of-range values and decimal or exponent markers.

### Doubled-delimiter decoding

Quote decoding consumes only views from complete lexer-admitted quote tokens.
The initial quote scan splits a directly copyable no-escape mode from an
escaped mode with paired interior delimiters. Escaped mode may count delimiters
first to allocate the exact decoded extent. It then copies the current byte and
advances the input cursor by one plus the delimiter equality. The lexer
invariant ensures two bytes exist whenever the skip is two. Input and output
cursors exhaust their admitted extents together. The string overwrite callback
passes the admitted output buffer as a span through the sparse copy path.
Embedded NUL, high bytes and
the other delimiter are preserved as bytes. The parser still owns the result
and rejects an empty quoted identifier in the same state. Tests compare these
paths against a reference expansion over dense and sparse escapes. Native
measurement covers escaping and the unchanged no-escape cases.

`ParseFailure` is an internal control mechanism. Move a completed lexical or
parser diagnostic into the rejection result to preserve its code, text and
offset without allocating again. An allocation failure while preparing that
diagnostic instead takes the `limit` transition. Both frontend entry points
transfer failures without allocating and keep only their existing private
state until return. The allocation handlers use constant auxiliary space and
add no traversal, retry or I/O. Verify successive cuts through token and AST
allocation, diagnostic preparation and transfer, followed by successful calls.
[SQL](../../../tests/sql_tests.cpp) · [catalog](../../../tests/catalog_tests.cpp) ·
[property](../../../tests/property_tests.cpp) · [frontend fuzz](../../../fuzzing/sql_frontend.cpp)

### SELECT result window contract [I]

The streaming mode here applies to SELECT without ORDER BY. The
[SELECT ordering model](select-ordering.md) defines candidate projection,
ordering and slicing for its mode.

Source syntax is scoped to the pinned [SQL/Foundation BNF](../../../grammar/iso/sql-foundation-2023.bnf.xml)
productions `result offset clause`, `offset row count`, `fetch first clause`,
`fetch first quantity`, `fetch first row count` and `simple value specification`.
The supported subset takes `OFFSET count ROW|ROWS` and then optionally
`FETCH FIRST|NEXT [count] ROW|ROWS ONLY`; FETCH can also occur on its own.
Counts are unsigned decimal tokens in BIGINT range or positional `?` parameters.
The six newly recognized words are contextual so names already accepted as
unquoted identifiers remain valid in identifier positions. `ROW` was already
reserved. An explicitly recognized FETCH `PERCENT` or `WITH TIES` form returns
`unsupported`; the rest of the grammar still requires `ONLY` and statement end.

`Q = {parse, bind, skip, emit, complete, rejected}` with `Q0 = {parse}` for
SQL input and `Q0 = {bind}` for a parser-produced AST. `D` adds optional count
expressions, a skip counter, an optional remaining-result counter and the
existing projection, filter and grouping state. Modes are plain and grouped
SELECT, each with absent/present offset and absent/present fetch; configuration
is fixed after binding. `Sigma` includes clause parsing, bind, selected-row or
group visit, projection, input exhaustion and fetch exhaustion. `Out` is a
statement/result, syntax/unsupported/invalid-argument error, or an existing
execution error. The lifecycle borrows parameters and the same immutable SELECT
input for the call and returns owned rows.

| Transition | Guard, effect and outcome |
| --- | --- |
| `parse -> bind` | Consume each admitted clause once in the specified order. A written count is an owning literal or parameter node, with the next encounter-order index for `?`; absent FETCH quantity lowers to BIGINT `1`. Missing OFFSET counts, malformed clauses and signed/fractional/out-of-range count literals reject with `syntax`. |
| `bind -> skip/emit/complete` | Bind projections, WHERE and grouping, then bind count parameters even on an empty input or zero fetch. Valid counts are nonnegative BIGINT. Offset defaults to zero, absent FETCH is unbounded, and explicit zero FETCH finishes with column metadata and no rows. Wrong count type, NULL, a negative parameter or parameter-count mismatch returns `invalid_argument`. |
| `skip -> skip/emit/complete` | Skip only a WHERE-selected row or an already formed group, decrementing the counter without evaluating its projection. Input exhaustion completes with no further rows. |
| `emit -> emit/complete` | Project and append a selected row/group using existing result guards. Decrement a present fetch counter; exhaustion ends projection and, for plain SELECT, ends further input traversal. Existing filtering/grouping consumes the original input before any grouped result is emitted. |
| `* -> rejected` | Existing checked binder/evaluator failures propagate. Discard the partial private result and leave the borrowed catalog unchanged. Standard allocation failures retain the existing exceptional boundary. |

**FE-WINDOW-1.** The window is over the current traversal of result rows, after
WHERE and grouping. It neither limits aggregate input nor establishes an SQL
ordering guarantee. Skipped projections and the unvisited plain-SELECT suffix
do not run, so row-dependent errors are observed only where execution visits
the relevant predicate/projection. Query validation and result column metadata
remain required even with zero fetch.
**FE-WINDOW-2.** Counters are decremented only after a positive check. Neither
their sum nor a narrowing conversion is needed, and they do not determine
allocation size. Existing input, work and output bounds apply to their original
operations. A large count cannot produce additional selected visits or an
unbounded wait; allocation, scheduling and input traversal retain existing limits.
**FE-WINDOW-3.** With both clauses absent, the executor follows the existing
traversal and projection path. Two contextual-keyword and clause-syntax witnesses,
an ordinal-binding witness, and bounded row/group/snapshot result cases must
check parser and executor refinement. The generated recognizer can only validate
the category sequence and does not prove the handwritten parser or numeric
range rules equivalent to the official grammar.

## FE-BIND and FE-TYPE: resolution and SQL value modes [I]

Authority: `bind_expression`, `bind_predicate`, `find_table`, `find_column`,
`validate_value`, `validate_column_value` and `coerce` in the
[executor](../../../src/execution/executor.cpp); the runtime
[`Value` variant](../../../include/glifistore/types.hpp).

`Q = {start, resolve, descend, combine, value, coerced, admitted, rejected}`,
`Q0 = {start,value}` for binding and assignment respectively.
`D = (expression, table_or_null, parameters, required_parameter_extent,
depth, inferred_type)`; `Modes = (binding_or_assignment, aggregate_permission, inside_aggregate,
value_type)` with a `value_type` from the admitted native scalar alternatives,
including NULL, exact numeric, calendar, clock and interval values.
Binding is a recursive helper, not a separate persistent bound-plan object.
`Out` at these helper boundaries is a returned `Type`/`Value` or an internal
`ExecutionFailure`; the enclosing execution entry point converts the latter.

| Transition | Guard and effect |
| --- | --- |
| `start -> rejected` | Null root or binding depth at least 128. |
| `start -> resolve -> admitted` | Literal validates; column exists in the supplied table; or parameter index is in range. Record maximum referenced parameter index plus one. |
| `resolve -> rejected` | Unknown table/column, missing parameter, column reference in VALUES, or invalid star use. |
| `start -> descend -> combine` | Recursively determine child types, checking supported arities/operators. |
| `combine -> rejected/admitted` | Check numeric/nullable-BOOLEAN operand rules, comparison compatibility and aggregate context; return the inferred type on success. |
| `value -> coerced/rejected` | For storage assignment, convert BIGINT to DOUBLE when the column is REAL. Coerce BIGINT or DECIMAL exactly to a declared DECIMAL column. Check NULL constraints, type identity, the VARCHAR byte bound and exact temporal column modifiers. |

**FE-BIND-1.** SUM/COUNT are the implemented aggregate functions. Nesting an
aggregate, using it in a forbidden context, `SUM(*)`, or a nonnumeric SUM operand
rejects. All projections and WHERE expressions are bound before SELECT row
iteration, including an empty relation or a predicate that selects no rows.
**FE-BIND-2.** Exact parameter extent must equal supplied parameter count at
normal execution return; extra and missing arguments are errors. Binding counts
references even when runtime filtering later yields no output.
**FE-TYPE-1.** Non-finite DOUBLE and text exceeding 1 MiB reject. Assignment
does not implement arbitrary string/numeric coercion. BIGINT-to-DOUBLE storage
conversion may round; numeric comparison separately avoids first rounding a
large BIGINT to DOUBLE. NULL selection/aggregation rules are defined below.
**FE-TYPE-2.** [The scalar models](sql-scalar-completion.md) define temporal and interval literals,
typed binding and comparison, exact DECIMAL casts and arithmetic, and shared
catalog validation for the new value alternatives.

Evidence: [catalog](../../../tests/catalog_tests.cpp),
[engine](../../../tests/engine_tests.cpp) and
[property](../../../tests/property_tests.cpp) boundary/type cases.

## FE-EXEC: scalar relational execution [I]

Authority: `run_select`, `run_statement`, `select`, `insert`, `update`, `erase`,
`evaluate` and `consume_work` in the [executor](../../../src/execution/executor.cpp),
with bounds from [`state.hpp`](../../../src/core/state.hpp).

- `Q = {validate_parameters, bind, choose_input, scan, evaluate, group,
  stage_assignment, validate_rows, emit, accepted, rejected}`;
  `Q0 = {validate_parameters}`.
- `D = (catalog/table, AST, parameters, row_position, groups, private_rows,
  staged_values, output, accounted_bytes, work_budget)`.
- `Modes = (statement_kind, delta_only_or_base_present,
  plain_or_grouped_select, numeric_or_BOOLEAN_or_NULL_operation)`.
- `Sigma` includes bind, visit row/expression, test predicate, stage/move value,
  append result and return. Normal `Out = ok(QueryResult) | err(Error)`.

| Transition | Guard and effect |
| --- | --- |
| `validate_parameters -> bind` | Validate supplied values, table/column references and context-specific expressions; an internal failure enters rejected. |
| `bind -> choose_input` | Projection count/context and GROUP BY rules are valid. Default SELECT borrows the base segment and delta in logical row order. An eligible explicit parallel copy may produce local owning rows. |
| `choose_input -> scan <-> evaluate` | Visit rows; absent WHERE selects all, otherwise only BOOLEAN true selects. NULL/false do not select. |
| `scan -> group -> emit` | Charge grouping key comparisons against the same statement budget, group selected ordinals using borrowed key cells, then evaluate projections per group. An unfiltered global aggregate borrows the whole logical row range. An empty global aggregate still has one group. |
| `scan -> stage_assignment -> scan` | UPDATE computes all assigned values from the original row, then nonthrowingly moves the prepared values into that private row. |
| `scan -> validate_rows -> accepted` | INSERT/UPDATE check row width, constraints, primary-key uniqueness and row/cell bounds before returning. |
| `scan -> accepted` | DELETE installs its retained unselected private rows and returns the affected count. |
| `evaluate/group -> emit` | Produce an owning row after result row/cell/accounted-byte guards succeed. |
| `emit -> scan/group/accepted` | Continue with another row/group, or return the completed SELECT result after the selected traversal finishes. |
| Statement admission selects SELECT | The mutable execution entry delegates to the const SELECT entry before inspecting a mutation target. Both entries share parameter validation, source resolution and checked result ownership. |
| `* -> rejected` | An `ExecutionFailure` reaches a checked execution or staging boundary. Transfer its owned error unchanged to the Result. Allocation and unrelated exceptions are separate exceptional exits. |

Here `*` denotes only states reached inside that entry point's try block, not all
possible C++/OS failures. The data domain assumes valid catalog row/column shapes,
ordinary Value alternatives and the stable, well-formed AST described above;
these private helpers do not defensively validate every representable malformed
container/graph or exceptional variant state.

**FE-EXEC-1.** SELECT reads a stable const catalog. Borrowed input or local
materialization stays alive until all group comparisons and projections finish.
Returned values own storage. See the [borrowed SELECT model](borrowed-select-input.md).
Recursive expression consumers can borrow literal, parameter and column values.
The evaluator retains computed temporaries only for their consumer. See the
[borrowed operand model](borrowed-expression-operands.md).
**FE-EXEC-2.** The work counter starts at 10,000,000 for SELECT/INSERT/UPDATE/DELETE;
`evaluate` entries and aggregate row iterations consume it, rejecting before
work exceeds the budget. COUNT(*) charges its member count at once. The
[contiguous column count](contiguous-column-count.md) charges two units per
member at once. GROUP BY and ORDER BY charge each examined key plus a
conservative TEXT comparison allowance before comparison. Ordinary expression
comparisons use the same TEXT allowance in addition to their expression charge.
Binding, copying/materialization and general row-scan overhead are outside the
accounting model. The counter bounds logical work units.
**FE-EXEC-3.** Result limits are 100,000 rows, 1,000,000 cells, 10,000 projections and
64 MiB of the executor's byte-accounting measure, not total heap consumption.
The [projection shape guard](sql-shape-admission.md) counts star expansion before
allocating expanded projection or result metadata.
SUM skips NULL; an empty SUM is NULL and COUNT is zero. BOOLEAN AND/OR implement
the source's three-valued result rules but evaluate both operands; a caller may
not assume short-circuit suppression of the other operand's error. Integer
arithmetic checks overflow/division guards; invalid/non-finite real results reject.
**FE-EXEC-4.** `run_statement(CatalogState&)` is not itself a transactional strong
exception-guarantee boundary: it can modify its supplied state before a later
error. The public Database statement path obtains atomicity by operating on a
separate candidate. It adopts that candidate after successful execution and
count-only catalog validation. See [`database.cpp`](../../../src/core/database.cpp).
This mutable path only acquires a target table for mutations. SELECT accepts
both direct table names and FROM trees through the const selector. A relational
SELECT has no separate mutation target to resolve. Dispatch uses the existing
bounded statement discriminator and retains no new state. Checks compare
the results of both entries for a FROM tree and confirm identical catalog bytes
after evaluation.
**FE-EXEC-5.** GROUP BY uses ordered containers internally.
[ORDER BY](select-ordering.md) specifies result order. Eligible bound scans and
exact reductions use [bounded batches](parallel-select-scans.md).
[Prepared joins](relational-joins.md) settle their operand batches before
projection. The opt-in [parallel materializer](parallel-select-materialization.md)
copies consolidated inputs before the existing traversal.
**FE-EXEC-6.** A prepared error transfers its diagnostic buffer to the checked
boundary in constant time and auxiliary space, retaining its code, message and
byte offset. No new diagnostic allocation is required after selection of the
error. Admission may still fail while allocating the original diagnostic.
An allocation-cut witness admits a long invalid-argument diagnostic and denies
all later allocations at both SELECT and command evaluation boundaries.

Evidence: [engine](../../../tests/engine_tests.cpp),
[catalog](../../../tests/catalog_tests.cpp),
[relational integration](../../../tests/relational_integration_tests.cpp),
[property](../../../tests/property_tests.cpp). Result-reference lifetime and
transaction/publication models are specified by the engine model, not replaced
by this executor abstraction.

## FE-CODEC: checked SQL catalog and V3 storage [I]

The [catalog validation model](catalog-count-validation.md) defines logical
shape, value, key and size checks during SQL staging. The
[validated extent model](catalog-size-reuse.md) pairs that count with its
accepted catalog owner. The [V3 schema stream](v3-schema-stream.md),
[typed record values](v3-row-values.md) and [catalog recovery](v3-sql-catalog-recovery.md)
define the checked storage representation and private reconstruction.

Native witnesses cover finite scalar values, exact typed row round trips,
overflow references, schema width and error propagation. The
[catalog regressions](../../../tests/catalog_tests.cpp) and
[V3 integration tests](../../../tests/v3_public_database_tests.cpp) exercise
the public contract.

## TL-GRAM: prototype grammar compiler and generated recognizer [I]

Authority: [`tools/grammar_compiler`](../../../tools/grammar_compiler/main.cpp),
[`grammar/sql.ebnf`](../../../grammar/sql.ebnf),
[generation comparison](../../../cmake/CheckGrammarGeneration.cmake).

`Q = {arguments, read, tokenize, lower, resolve, nullable_first, follow,
left_corner_check, predict_check, generate, write, accepted, rejected, usage}`;
`Q0 = {arguments}`. `D` contains source/tokens, expanded productions, name-index
map, nullable bits, FIRST/FOLLOW sets, DFS colours and output bytes.
`Modes = {self_test, check, generate}`. `Out = exit(0) | exit(1) | exit(2)` with
stdout/stderr or a generated header; internal validation uses caught exceptions.

The successful generate path follows the named states in order. Check mode stops
after predict/productivity checks; self-test mode runs fixtures. Invalid argument
shape returns usage/2; parse, grammar, allocation or checked output failure caught
by main returns rejected/1. Generation finishes serialization in memory before
touching its output. It borrows the completed buffer for the checked publication
step rather than creating a second owning copy.

| State and guard | Transition and outcome |
| --- | --- |
| `generate`, the complete header is valid | Admit the caller-selected output entry and create its parent directories as needed. The destination must be absent or a regular file. Reject a symbolic entry without following it. |
| `write`, destination admitted | Use the same staged writer as assurance status. Create an exclusive scratch directory within the output directory, write the complete header there and check close. |
| `write`, staging or writing fails | Remove only the owned staging directory, preserving any previous output bytes. Return the existing process failure. |
| `write`, staged bytes complete | Rename onto the selected entry and release staging. Other hard links retain their prior bytes. |

For `B` generated bytes, publication writes `B` bytes in sequence and keeps
one serialized buffer and one staged file. Directory creation and same-filesystem
rename follow the stable namespace assumptions of the assurance model. Verify
ordinary byte reproduction, preservation of a symbolic peer, hard-link
isolation and staging cleanup.

**TL-GRAM-1.** Source/lexical checks enforce 1 MiB and 65,536 non-end tokens;
lowering permits at most 2,048 expanded productions and nesting 128. EBNF groups,
optionals and repetitions introduce reserved `_ebnf_...` productions. Undefined
references and duplicate/reserved user production names reject.
**TL-GRAM-2.** For a fixed finite terminal set `T` and production set `N`, the
abstract analysis domain is
`{false,true}^N x P(T)^N x P(T union {$end})^N`, ordered pointwise. Expanded names
are indexed during lowering with ordered lookup. Once references are validated
in encounter order, analysis follows these guarded transitions:

| State and event | Guard, transition and outcome |
| --- | --- |
| Nullable seed | An empty alternative makes its parent nullable. In an alternative containing only nonterminals, each occurrence contributes one pending predecessor. An alternative containing a terminal never becomes nullable. |
| Nullable propagation | A newly nullable rule wakes each dependent occurrence once. When the last predecessor is satisfied, mark the parent nullable and enqueue it only on its first transition. |
| FIRST seed | Visit each alternative through its nullable prefix, including its first nonnullable symbol. A terminal in that prefix seeds its parent. A nonterminal adds a propagation edge from that symbol's rule to the parent. |
| FOLLOW seed | Visit each alternative from right to left with the FIRST set and nullability of the current suffix. At a nonterminal, these facts seed its FOLLOW and add an edge from the parent's FOLLOW if the suffix is nullable. Then extend the suffix by one symbol. Seed the start rule with the end marker. |
| Set propagation | Queue each newly inserted membership fact exactly once and pass it only along the source rule's outgoing edges. Empty queues denote the least solutions. |

Let `S` count symbol occurrences plus alternatives, `N` expanded productions
and `T` distinct terminals. Nullable work after indexing is `O(S+N)). FIRST
and FOLLOW each retain at most `O(S+N)` dependency edges and `O(N(T+1))`
facts. Seed calculation and propagation use at most
`O((S+N)(T+1) log(T+2))` terminal comparisons in total, each bounded
by the compared spelling lengths. FOLLOW uses one reusable suffix set per
alternative and does not copy source suffixes. Before inserting a new fact,
charge its terminal bytes plus 64 accounting bytes against a shared 16 MiB
FIRST/FOLLOW budget. Existing facts cost no additional budget. Exhaustion stops
the tool before validation or generation can publish an artifact. This budget
limits distinct fact cardinality and repeated terminal storage, excluding
container overhead beyond the accounting weight. Node-backed worklist references
are valid until propagation finishes, before the owning sets can be destroyed
or published. Within the budget, the original source/token/depth admission and
the order of reference, left-recursion, predict and productivity diagnostics
are unchanged.
Compare generated bytes against the original tool and cover repeated
dependencies, nullable chains and long alternatives.

For a sequence `S`, let `A(S) = (F, n)` be its FIRST set and nullability.
The empty sequence is `({}, true)`. For adjacent sequences with summaries
`(F, n)` and `(G, m)`, their concatenation has summary
`(F ∪ (G if n else {}), n ∧ m)`. The operation associates since the third
FIRST contribution is admitted exactly when both earlier sequences are
nullable. Predict construction extends its prefix only through nullable
symbols and can stop after its first nonnullable factor. FOLLOW seeding
walks from the right and prepends one symbol to the current suffix. When the
prepended symbol is nonnullable, the existing suffix terminals are no longer
needed and its private set can be reused. It must seed FOLLOW for that
position before replacing the suffix. Keep the existing fact budget, seed
order and first rejection. Return the checked prefix summary by ownership
so publishing prediction data need not rebuild the accumulated set. Both
orientations use the set composition above, with constant metadata and no
added traversal. The tool self-test checks both against an explicit sequence
oracle; generated bytes are compared with the previous source.

**TL-GRAM-3.** Left-corner DFS rejects a cycle through nullable prefixes. Alternative
PREDICT sets must be disjoint; a production whose FIRST is empty and nullable is
false rejects. These predicates concern the lowered prototype grammar.
**TL-GRAM-4.** Generation emits keyword/FIRST/FOLLOW metadata **and** a boolean
recursive-descent recognizer with depth/token limits. That recognizer builds no
AST; its rejection does not distinguish grammar mismatch from its budget limit.
The runtime handwritten SQL Parser uses generated reserved-keyword metadata, not
the generated recognizer as its AST parser. No language-equivalence claim connects
either implementation to the official ISO XML.

The generated recognizer has `Q = {enter_rule, select_alternative, match_symbol,
return_true, return_false}`, data `(tokens,cursor,depth)`, mode `rule_index`, and
boolean output. A terminal match advances cursor; a selected alternative recursively
matches its sequence, with depth at most 128. Top-level recognition succeeds only
after the start rule succeeds and consumes every token, and rejects more than
65,536 input tokens. Failed alternatives are not a general backtracking parser.

Evidence: compiler `--self-test`, [SQL generated-recognizer cases](../../../tests/sql_tests.cpp)
and same-input [generation comparison](../../../cmake/CheckGrammarGeneration.cmake).
Identical bytes in that controlled comparison do not prove reproducible binaries
or deterministic arbitrary SQL/concurrent execution.

## TL-ASSURE: bounded metadata ingestion [I]

Authority: [assurance tool](../../../tools/assurance/main.cpp).
For the repository metadata and status inputs, open the stream, collect the
admitted prefix, then accept on end-of-file or reject on an extra byte or I/O
failure. The 1 MiB ceiling applies to bytes from the opened stream rather than
the current size of its path. Every read requests at most the remaining budget
plus one probe byte. On excess, discard the private prefix before parsing or
comparing it. A failed read follows the tool's existing checked process exit.
Valid metadata decoding and status bytes are unchanged. Test exact extent,
one extra byte, partial final reads and injected stream failure.

### Repository containment and staged assurance status [I]

The invocation owns one canonical repository directory. Modes are metadata
check, status regeneration and self-test. A JSON path is a claim about a
file within that directory. The claim carries no authority to read or write
a different root. Status regeneration has one destination, `docs/status.md`
under the selected repository.

| From | Guard | Action and outcome |
| --- | --- | --- |
| Resolve repository | The invocation names an existing directory | Canonicalize it once and use its path components as the boundary. |
| Resolve input or reference | A name is nonempty, relative, and contains no parent traversal | Resolve it on the filesystem. Require a regular file strictly below the canonical repository by component comparison. A symlink can resolve to an admitted file within the repository. |
| Reject an input or reference | Resolution fails, the target leaves the boundary or the target is not a regular file | Reject before reading that file or accepting the associated traceability edge. Exit with the existing validation failure status. |
| Prepare status publication | Metadata validates, the generated status fits the 1 MiB comparison limit, the canonical `docs` directory is directly under the actual repository, and the destination is missing or a regular file entry | Exclusively create a staging directory beneath `docs`, bounded by 32 attempts, and own its staged file and cleanup. Reject symbolic destinations and redirected parent directories. |
| Write status | The output is staged and acquired | Write and close the complete generated bytes, checking the stream. Any preparation, write or close failure preserves the previous destination. |
| Publish status | Preparation completed and the closed stream reports success | Rename the staged file to the destination within the same filesystem and report success if the rename succeeds. Ownership of the new file is transferred. A previous hard link can refer to an independent file whose bytes remain untouched. Remove the owned staging directory. |

Each path consumes its name bytes and ordinary bounded filesystem resolution
once per reference. Equality uses whole path components, so similarly named
sibling directories cannot qualify. Work and retained metadata are bounded
by the existing input ceiling. Status preparation adds one file of generated
bytes and a bounded number of path operations. The old file remains present
until rename succeeds, or initially absent until the new file is published.
Cleanup is scoped to the exclusively created directory and uses the ordinary
filesystem outcome. The tool assumes a stable repository namespace during
each invocation. It does not coordinate adversarial concurrent namespace
replacement or request physical durability for generated Markdown.

The native self-test must check admitted paths, leaf and parent symlink
containment, sibling-prefix separation, rejected destinations, creation of a
missing status and replacement of a hard-linked status. Verify that rejection
does not touch its referenced file and that publication keeps exact bytes and
removes staging output.

## TL-ISO: official grammar structural audit and import [I]

Authority: [`Reader`/`report`](../../../tools/sql_grammar_audit/main.cpp),
[source manifest check](../../../cmake/VerifySqlGrammar.cmake),
[repeated generation](../../../cmake/AuditSqlGrammar.cmake),
[structural IR model](official-grammar-ir.md).

`Q = {arguments, read, utf8, prolog, inert_doctype, element, attribute, text,
inventory, report, accepted, rejected, usage}`, `Q0 = {arguments}`.
`D` contains input/offset, element stack, node count, attributes and sorted
definition/reference/semantic-marker inventories. `Modes = {self_test, audit, import}`;
`Out` is exit 0 with the selected artifact or test result, exit 1/error, or
exit 2/usage. Reader failures use exceptions contained by the process entry point.
Import mode also records a typed structure of ordered nodes with source spans.

`read -> utf8 -> prolog -> [inert_doctype] -> element <-> attribute/text/inventory
-> report -> accepted` is the normal audit relation. Guards reject invalid UTF-8/
XML characters, trailing input, unknown/misplaced vocabulary, duplicate definitions
or attributes and malformed structure; an inventory with no definitions rejects.
The bounded reader admits at most 1 MiB,
100,000 element nodes, depth below 128, vocabulary names up to 128 bytes, eight
attributes per element and attribute values up to 4,096 bytes.

**TL-ISO-1.** Optional internal ELEMENT/ATTLIST declarations are inert; no resolver
or entity table is installed. External DTD references/entity declarations reject;
only the five predefined entities and valid numeric character references expand.
**TL-ISO-2.** Structural success retains unresolved/external references and textual
semantic-rule markers; it does not erase or claim to implement their meaning.
`parser_generation_ready` is always false in the report.
**TL-ISO-3.** Standalone audit success authenticates no source. The CMake wrapper
first compares the reviewed artifact name, length and SHA-256 with the pinned
manifest, then reproduces both audit and IR bytes in independent directories
and checks their inventories.
Neither source authentication nor inventory reproducibility establishes SQL
semantics, corrigendum application or runtime parser equivalence.

Evidence: auditor `--self-test`, CTest provenance/reproducibility cases and
[SQL conformance limits](../sql-conformance.md).

## TL-ASSURE and TL-POLICY: evidence/source validation [I]

These are separate process models with no authority to execute or certify the
tests described by metadata.

| Component | Control states, data and modes | Guarded completion and output |
| --- | --- | --- |
| [Assurance tool](../../../tools/assurance/main.cpp) | `Q={arguments,read,parse,validate,render,compare,write,accepted,rejected,usage}`; data is JSON text/tree, ID maps and generated Markdown; modes self-test/check/write-generated. | Parse the supported JSON subset, validate references/fields, render status, then compare existing bytes or write generated bytes. Main catches std exceptions into exit 1; usage is 2 and checked success 0. |
| [Source policy checker](../../../tools/cpp23_policy/main.cpp) | `Q={arguments,inventory,ready,read,tokenize,inspect,join,merge,sort,report,accepted,violations,tool_failure,usage}`; data is sorted paths, lexical tokens, expected-return function counts, private outcome slots and diagnostics. Modes are self-test and repository check with one through four participants. | A completed scan with no diagnostics returns 0. Source violations return 1. Usage, inaccessible or unsupported lexical input, and caught tool or resource failures return 2. |

For both models, `Q0={arguments}`; `Sigma` contains argument dispatch, staged
read/parse/inspect/emit operations and their outcomes. Terminal outputs and modes
are those in the table; an instance does not resume after returning from main.

**TL-ASSURE-1.** The metadata reader checks a 1 MiB bound on bytes read from the
opened stream and JSON depth at most 32. Duplicate object keys and unsupported
number or escape forms reject.
Filesystem input is assumed stable during the read. The repository containment
refinement resolves references beneath the canonical root. Artifact checksum
validation belongs to the individual evidence gates.
**TL-ASSURE-2.** IDs are globally unique; references resolve; locally_verified
records require implementation/tests and passed evidence references. Certification
must be false, DAL unassigned, and hazards/gates open. Successful validation checks
these declarations and generated-status consistency. Independently executed
verification, acceptance of hazards and gate closure have their own authority.
Status regeneration publishes one completed file by same-filesystem rename.
**TL-POLICY-1.** The checker inventories owned production/header/tool/example
extensions, with 8 MiB per source and at most 10,000 files; it sorts paths and
diagnostics. Comments and supported literals are opaque to its lexical scan.
Include operands remain opaque to allocation/expected checks but are inspected
by the [platform-boundary refinement](platform-boundary.md) as dependency tokens;
malformed/unsupported lexical forms fail rather than pass silently.
**TL-POLICY-2.** Raw allocation tokens, reserved allocation/termination symbols,
recognized expected declarations lacking nodiscard, the exact Result alias and
the explicit path/name/overload-count contract inventory are checked. This is
not C++ semantic analysis or macro expansion: arbitrary aliases, classes/signatures,
newly fallible APIs, result handling and ownership are not proven by acceptance.
The precise reserved symbols/lexical restrictions remain in the
[mandatory policy](../../development/cpp23-policy.md).
The same bounded token pass rejects direct `.detach(` or `->detach(` member
calls in the owned concurrency directories under CP.26. The path guard
limits the rule to worker-module code and literals and comments stay opaque.
The scan visits `O(T)` tokens per source and holds no extra token inventory.
Compile-time rules and the clang-tidy profile cover their documented scopes.
Check direct and pointer-form rejection and the unaffected lexical fixtures.
**TL-POLICY-3.** The platform refinement restricts its maintained list of native
headers, target macros and API identifiers within `include/` and `src/`, permitting
native implementation details under `src/platform/`. The common VFS has one
explicit selector include; direct backend leakage and nonliteral core include
operands reject. This is a bounded lexical dependency guard, not transitive
include analysis, macro expansion or a cross-platform equivalence proof.

After normalization, the leaf still uses the exact native-header inventory
and suffix rule. A path with directories walks the slash-terminated directory
components once and compares each complete component with the fixed native
directory inventory. Empty or partial components cannot create a native
match. With `B` path bytes, `D` directory components and `P` inventory entries,
the directory pass performs `O(B + D P)` work for bounded inventory names,
borrows the normalized path and allocates no new storage. Check native
directories at the root and after normalization, and admit similar names.

**TL-POLICY-4.** Repository checks use one participant by default. `--jobs N`
selects one through four participants including the caller. The sorted path
inventory and contract table remain immutable until the check finishes. The
caller owns the executor, paths, output slots and accumulated diagnostics.

| State and guard | Transition and outcome |
| --- | --- |
| `arguments`, jobs and invocation are valid | Build the serial path inventory and enter `ready` on success. Invalid jobs enter `usage` and return 2. |
| `ready`, one participant or executor startup fails | Read, tokenize and inspect the next path on the caller. Send its outcome to `merge`. |
| `ready`, an executor and more than one path remain | Admit the next contiguous window of at most the configured participant count. A task owns one source file, its token and diagnostic storage, and its exclusive outcome slot. |
| `join`, callbacks finish successfully | Advance to `merge` with all initialized window outcomes. No worker retains a borrow. |
| `join`, the batch fails | Discard all window outcomes after the executor has quiesced. Release the executor and continue from the same path on the caller. |
| `merge`, next path has a checked read or lexical failure | Emit the first failure in path order and return 2. Earlier accumulated source violations remain private. |
| `merge`, window succeeds | Move diagnostics into the caller's collection in path order. Continue from `ready` or sort and report when no paths remain. |

Only the caller emits output. The live file and parse count cannot exceed the
configured participant count. Each parsed file retains the 8 MiB input bound.
Within scope, file contents and paths remain stable for the check. The tool
does not acquire an atomic filesystem snapshot. With stable input and successful
resource use, joining and merging in path order produce the same diagnostics,
first checked failure and exit status as serial inspection. Executor failures
can select the serial path because file inspection has no output side effects.

### Expected-return declaration inspection

The public-header inspection has two lexical passes over the same token span.
The first pass maintains angle depth and a stack of pending `Result` or
`std::expected` angle opens. Every lexical `<` and `>` contributes to depth
as in the previous scan from each candidate. A closing angle resolves the last
candidate if it is at the current depth. An unmatched closing angle at depth
zero has no effect on a future candidate. Pending candidates that reach the
end of the span are reported as unbalanced when inspected in the second pass.

Each candidate stores two 32-bit words. Its entry holds a pending depth and
the previous pending entry until matched. A successful match replaces these
with the closing token index and depth zero. Entries stay in the candidates'
original encounter order. The 8 MiB input budget and positive byte width of
every token bound all token and candidate ordinals. With `T` tokens and
`C` candidates, pairing uses `O(T)` amortized work and `O(C)` additional
space. Every candidate occupies the bytes of its identifier and opening angle
in the input, so `C` is at most one seventh of the admitted source bytes.

The second pass visits each candidate and its cached match in order. Attribute
state is reset by a source token `;`, `{` or `}`. Within a declaration, an
opening attribute marker permits an unqualified `nodiscard` preceded by an
opening marker or comma. The next closing marker makes this witness effective
until reset. Additional opening markers share the next closing marker, which
preserves the prior lexical tests even for nested or malformed attributes.
Incomplete witnesses have no effect. Direction of the return type,
declaration shape, counts, messages and their encounter order keep the
existing checks. No token views outlive the file inspection. The pass is
linear in tokens and candidates, plus map insertion for the recognized
function spellings and normal diagnostic/output costs.

Compare candidate matching and attribute witnesses against direct lexical
reference scans, including unmatched angles, opaque tokens and malformed
attribute groups. Compare ordered diagnostics and function counts as well
as successful source-policy checks.
Completion relies on the bounded executor, the native filesystem and allocator.
There is no scheduler-independent timeout or tool qualification claim.

Evidence: each tool's `--self-test`, CTest metadata/source checks and the retained
[verification campaigns](../../../engineering/evidence/). Tests and source scans
exercise the models; they do not qualify these tools.

## TL-CLI: interactive process [I]

Authority: [`cli/main.cpp`](../../../cli/main.cpp).
The [CLI session model](cli-session.md) covers bounded input, ownership of an
explicit transaction, autocommit, session cleanup, and exit statuses. The
[process test](../../../cmake/CheckCliSession.cmake) exercises the CLI and
verifies committed rows after reopening the same file in another process.

## TL-VERIFY: configuration and campaign orchestration [I]

Authority: [profile runner](../../../scripts/verify.cmake),
[presets](../../../CMakePresets.json),
[quality targets/labels](../../../cmake/QualityChecks.cmake),
[API probe cache](../../../cmake/VerifyCpp23.cmake), and
[workflow definitions](../../../.github/workflows/).

`Q={validate,prerequisites,configure,build,execute,collect,accepted,failed}`,
`Q0={validate}`. `D` includes build ownership/cache, input fingerprints, selected
targets/test inventory, subprocess status, logs and artifacts.
`Modes={check,verify,races,analyze,coverage,fuzz}`; trigger origin
`{local,PR,push,scheduled,manual}` is orthogonal. Each subprocess invocation/status
is an observable event. A nonzero status or timeout enters failed with a CMake
error; accepted means only the selected profile completed successfully.

| Mode | Implemented successful path after validation |
| --- | --- |
| check | Format/workflow prerequisites; Debug configuration; quick target; quick-labelled tests. |
| verify | Format/workflow prerequisites; ASan/UBSan configuration/full build; full native suite; installed-package consumer. |
| races | Separate TSan configuration; race target; concurrency-labelled tests. |
| analyze | Scoped clang-tidy configuration/build; record actual analyzer version. |
| coverage | Coverage build; invoke the coverage collector once. |
| fuzz | Instrumented harness build; establish owned corpus/artifact directories; run each bounded harness. |

**TL-VERIFY-1.** One `build/` tree is reused, with an existing checkout-ownership
check and selected output symlink/ownership guards. Different profiles must not
operate concurrently in that tree. Presets reset the instrumentation switches;
unsupported/conflicting configurations reject. Compile jobs, test jobs and
subprocess timeouts are finite campaign controls, not engine WCET guarantees.
Before recording each invocation, reject a symbolic link at either the log
or its replay command, including a dangling link. Reject before writing either
entry or launching the step. Check two paths per step in a stable, caller-owned
directory. A concurrent replacement after validation is outside this guard.
Exercise both entries against a sentinel and a missing target, checking that
the other entry and target retain their original state.
**TL-VERIFY-2.** API compile probes may be reused only on the implemented matching
compiler/header/probe fingerprint. Source policy uses its executable, source
dependencies and generated inventory to invalidate the success stamp, including
file removal/rename. These are build-system reuse contracts, not adversarial
source/filesystem-snapshot proofs. Changed dependencies must invalidate reuse.
**TL-VERIFY-3.** Labelled selection is maintained explicitly, not inferred to
cover every concurrent path. Empty selections fail. Formatting, metadata checks,
static analysis and runtime tests discharge different obligations; one successful
stage cannot stand in for another missing stage.

The development wrapper's `test` command, including invocation without a
subcommand, delegates to CTest in the current checkout's `build` directory. CTest
owns discovery and execution. If it discovers no tests, return failure just as
the profiled tests do. A populated suite keeps the CTest result and diagnostics.
The wrapper operates on the already configured build and delegates selection.
Verify empty, successful and failing suites through the wrapper's normal entry
point.

**TL-VERIFY-4.** The native workflow selects ASan/full and TSan/race campaigns;
format/tool bootstrap/package checks are performed once in the ASan leg. Extended
analysis/coverage/fuzz profiles are scheduled or manually selected, with bounded
parallel jobs and report retention. A workflow definition is a configuration,
not evidence that a hosted job has actually run successfully.
**TL-VERIFY-5.** Fuzz configuration requires an actual libFuzzer/ASan/UBSan link
probe, not only a Clang compiler ID. An unavailable runtime is a failed prerequisite.
The runner can select `GLIFISTORE_FUZZ_CXX` for fuzz, or `CXX` for other explicit
compiler selection; a changed compiler causes fresh CMake cache/object generation
in the same tree. Verification logs/tooling are retained. Raw preset invocation
does not perform that compiler-selection transition. Runtime archives are not
manually combined across compiler versions by this protocol.
**TL-VERIFY-6.** Before running a step, write a POSIX shell replay of the
admitted command to its companion `.command` file. The record carries the
checkout working directory and preserves the same ordered arguments as the
direct CMake launch. Quote each path or argument as one word, including embedded
apostrophes, whitespace and shell metacharacters. A replay first changes to the
recorded directory and launches the command only if that change succeeds.
Recording does not invoke a shell. The caller chooses when to replay and supplies
the current filesystem, environment and installed tools. The record describes the
invocation even when the direct subprocess fails or times out.

The admitted profiles have a fixed bound on the number of arguments per step.
For `A` bytes of working directory and arguments, recording takes `O(A)` time,
temporary bytes and output bytes. The replay regression compares the exact
working directory and argument bytes observed by a direct tool and by the
recorded step launched from another directory.

### TL-COV: fresh coverage collection [I]

Authority: [`scripts/coverage.cmake`](../../../scripts/coverage.cmake).
`Q={validate_build,resolve_tools,inventory_objects,own_output,inventory_tests,
run_tests,inventory_profiles,merge,export,report,accepted,failed}`; start is
validate_build, mode native coverage. Data includes build/compiler identities,
executable/test inventories, raw profiles and summaries. Every guarded failure
terminates the script rather than publishing a passing result.

**TL-COV-1.** Build ownership and coverage configuration, matching Clang/LLVM tool
major versions, 1..512 existing in-build executables, output ownership, nonempty
CTest inventory and absence of disabled tests are checked before execution.
The raw directory is reset for a fresh campaign. Test failure rejects before merge.
**TL-COV-2 [I].** Associate
each native test/tool invocation with one generated executable identity using
CTest's coverage-only environment mapping. A fallback `unassigned` profile
directory must remain empty. Merge only profiles belonging to the same executable;
do not merge the counters of different `main` functions or binary-specific inline
mappings merely because their symbol names match. Bound the entire campaign to
1..4,096 profiles and at most 128 MiB, with strict merge failure handling.
When the optional SQL comparison is enabled, register its executable before the
coverage inventory and route all three comparison tests to that executable's
profile directory. The report covers linked production sources under the existing
source filter. The experiment driver and external engine stay outside the report.

**TL-COV-3 [I].** Produce
separate JSON/text reports for each executed binary, restricted to mapped owned
production include/src/tools/cli sources. Reject profile/mapping diagnostics
instead of treating a zero tool exit status alone as sufficient. A report must
have nonempty mapped functions/lines and executed lines, and fit the 8 MiB summary
limit. Binaries without observed execution are listed as `not_executed`, without
inventing zero coverage. The campaign index must not sum or average overlapping
binary reports into a global percentage. These reports establish no MC/DC,
independent verification, correctness coverage or acceptance threshold.

The earlier global-profile implementation emitted mismatched-function diagnostics
when counters from distinct binaries were merged. Its percentages are not an
accepted baseline. The corrective contract was specified before implementation;
the retained local campaign exercises the isolated reports without those diagnostics.

### TL-FUZZ: input-driven harnesses [I]

Authority [SQL harness](../../../fuzzing/sql_frontend.cpp),
[V3 file harness](../../../fuzzing/paged_file.cpp) and [profile runner](../../../scripts/verify.cmake).

The SQL harness compares statement alternatives on repeated success and
diagnostic code, message and offset on rejection. It also checks token views
and terminal offsets.
The V3 harness checks rejection, file preservation and stable recovery
across a second open with admitted healthy and recoverable file pairs.
Neither harness publishes production data.

The runner uses a fixed seed and input, runtime and memory limits.
The witness set is bounded. An ordinary SQL or file rejection is a
checked outcome. An assertion or sanitizer failure rejects the campaign.

### TL-WF: workflow validator bootstrap [I]

Authority: [`scripts/check-workflows.cmake`](../../../scripts/check-workflows.cmake),
[version](../../../.actionlint-version) and [hashes](../../../.actionlint-checksums).
`Q={version_spec,select_tool,check_version,select_asset,verify_archive,download,
extract,check_workflows,accepted,failed}`; `Q0={version_spec}`.
`D` includes version, local executable, host architecture, expected/actual hash,
archive and exit status. `Modes={offline,explicit_download}`; `ACTIONLINT` is an
explicit executable override, not permission to ignore its version.

An exact-version installed tool proceeds to check_workflows. Otherwise an admitted
macOS architecture may use a verified archive cache; a missing archive downloads
only with explicit `DOWNLOAD=ON`. Downloaded/cached archive SHA-256 must match the
pinned manifest before extraction and subsequent executable-version validation.
An explicit override version mismatch, bad archive hash, absent admissible tool,
unsupported bootstrap host, network failure, validator failure or timeout enters
failed. A mismatching PATH tool can instead trigger the admitted cache/download
fallback. Optional host ShellCheck/Pyflakes integrations
are disabled for this invocation.

**TL-WF-1.** Offline mode never initiates a download. Integrity checking of a
pinned archive is distinct from qualification of actionlint, compiler/SDK pinning
or a guarantee about all workflow shell commands. Local override version checking
is not a cryptographic authentication of that installed executable.

Supporting process contracts: the [formatter](../../../scripts/format.cmake)
selects/version-checks its tool, inventories current native files, then writes or
checks each file and rejects a failed invocation.

### TL-PKG: installed package and CLI smoke [I]

Authority: [install targets](../../../CMakeLists.txt),
[smoke helper](../../../scripts/verify-install.cmake) and
[independent consumer](../../../examples/quickstart/CMakeLists.txt).
Modes are static and macOS shared. Smoke states are
`identify_build → admit_layout → stage_install → start_cli → configure_consumer → build_consumer
→ run_consumer → remove_stage → accepted`. A failed stage returns failure and
retains its named workspace for diagnosis. Before creating that workspace, check
the configured build's ownership and admit its effective installation layout.

CMake generates a layout record per configuration from the same directory
expressions used by the package installation. The record identifies the
executable, library and include directories. Admit only complete records with
nonempty relative paths that remain inside the staging prefix after lexical
normalization. A missing record, absolute destination, malformed value or
escaping path rejects at `admit_layout`, before invoking the installer or
creating install output. A single-configuration build without a build type
uses the unnamed layout record. The generated install rules and layout must
belong to the same stable configured tree.

The admitted staging transition creates a fresh workspace and invokes the
ordinary CMake installer with an explicit workspace prefix. Unset `DESTDIR` and
`CMAKE_INSTALL_MODE` for that subprocess to keep the staging prefix and obtain
ordinary copies when the caller stages or links packages for another purpose.
Read the installed CLI and package configuration from their
admitted path suffixes, then reuse the existing SDK and consumer checks. The
layout validation touches three paths and the two installed lookups take constant
path operations. Installation and consumer work still depend on package size.

The smoke regression must observe an absolute or escaping destination rejected
before an install helper runs, valid nested paths and paths with spaces, and a
valid install invocation whose caller has set `DESTDIR` and opted into symlinks.
The latter test observes the child environment and its admitted workspace prefix.

With relative executable and library install directories, prefix substitution
preserves the relative location of the shared libraries. In macOS shared mode,
the installed CLI uses a loader-relative search path from the executable
directory to the library directory. Each shared library can resolve siblings
through its own loader-relative search path. An ordinary install with explicit
absolute destinations uses the configured absolute library directory for the CLI.
Static builds require no added runtime search paths. Existing user-specified
install search paths remain available, and CMake's native loader settings apply.

The smoke check starts the staged CLI with `--help` to exercise the loader
before it runs database operations. It then finds the staged package, configures
the independent C++23 consumer, links it to the exported engine and runs its
query check. The shared regression is an install with a nested executable
directory and a custom library directory, launched from an overridden prefix.

## Proposed frontend/planner refinements [P]

The current architecture has a [private bound scalar lowering](borrowed-select-input.md)
for admitted local SELECT expressions. An independent fully bound relational IR,
logical/physical plan graph, cost optimizer, join planner and general
vector/parallel SQL execution pipeline remain open.
The [logical relational accounting proposal](relational-logical-work.md)
defines the additional contract boundary needed to decouple observable
work from the physical operator's comparison and scheduling strategy.
Future implementation must first specify its own modes, failure boundary, data
invariants and source-to-model refinement obligations. The proposed pipeline is:

`parsed --resolve/typecheck--> bound --relational_lowering--> logical
--validated_rewrite/cost_selection--> physical --open/next/close--> completed`.

**FE-P-1.** A bound IR would own stable catalog identities and explicit types;
binding success would establish name/parameter/type totality under a defined
catalog/schema epoch. Invalid schemas/unsupported semantics would reject before
operator execution. This does not describe the current name-lookup helper.
**FE-P-2.** Each rewrite would require a semantic-preservation obligation over
bags, NULL/error behavior, precision and snapshot visibility; a cost estimate
would not itself prove equivalence or optimality. Join enumeration, indexes and
segment pruning require separate proposed operator contracts.
**FE-P-3.** Each future physical operator would specify states such as
`constructed,opened,producing,exhausted,failed,closed`, permitted repeated calls,
batch ownership/validity, cancellation and cleanup. SIMD/vector/parallel modes
would need scalar-reference equivalence and numeric-reduction contracts before
being claimed implemented. These proposed states create no current runtime API.

No prose model here closes SQL conformance, exhaustive exception/failure coverage,
formal refinement, determinism or assurance gates. The source links and associated
tests make these assumptions and obligations reviewable; formal verification would
require explicit executable models, abstraction mappings and separately recorded
proof/model-checking evidence.
