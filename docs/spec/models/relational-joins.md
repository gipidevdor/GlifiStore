# Joined tables and derived sources

Design review for GFS-SQL-001, GFS-TX-TABLE-001 and GFS-MODEL-001. The
[pinned SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml)
defines `table reference list`, `parenthesized joined table`, `cross join`,
`qualified join`, `natural join`, `named columns join` and `derived table`.
The supported forms and scope transitions below are implementation-derived [I].
The [LATERAL model](sql-lateral.md) extends the states with captures and dependent
invocations. Optional partitioned joins and other table-primary forms such as
UNNEST and JSON_TABLE remain open, along with SQL:2023 Core qualification.

## State and transitions

The initial state is an admitted SELECT parsed from untrusted SQL. A read owns
one pinned immutable catalog or transaction-private view. The syntax owner
retains each FROM table-reference tree and the nested SELECTs it names. Each
query block resolves its own FROM scope against the same snapshot and bound
parameter sequence. Modes are INNER, LEFT, RIGHT, FULL and CROSS. Qualified
joins use an ON predicate or a USING list. NATURAL derives its list from both
operands. A comma in FROM denotes a product of complete table references.

A contextual `ON` or `USING (… )` starts a condition only when a qualified
join is awaiting its suffix. Propagate that state through an unparenthesized
right operand, including a CROSS or NATURAL factor inside it. A comma or
table parenthesis starts a fresh table reference. In other positions these
names can be implicit aliases under the ordinary identifier rules. Explicit
or quoted aliases resolve before testing for a trailing condition.

| From | Guard and action | Outcome |
| --- | --- | --- |
| Parse | Read a named table, a parenthesized joined table, or a parenthesized SELECT with a correlation name. Charge each named or derived leaf against the current block's 64-source bound before parsing the leaf or allocating its names. Aliases count separately even when they name one catalog table. Parentheses group existing leaves and a derived SELECT starts its own block. An explicit join takes precedence over a comma. Parentheses and pending ON/USING clauses determine nested operand boundaries. | A checked tree owns ordered operands, conditions and aliases. A 65th leaf returns `limit` before binding or evaluating any source. An ON/USING-free CROSS or NATURAL join forms immediately. An explicit USING list is nonempty and contains only column names. A list alias is introduced by AS. |
| Observe | A transaction starts to evaluate the statement. Visit the FROM tree left operand first. A derived operand visits its own SELECT at that position. Then visit each expression SELECT in parser encounter order, including expressions that may be skipped. | Register each base table name against the current transaction view under the existing dependency cap and prefix contract. A derived correlation name never supplies a catalog key. |
| Describe | Bind children before their parent, even for empty inputs. Resolve a named table against the catalog and a derived SELECT in its own scope. Apply an optional derived column list of exactly the input width and distinct names. Resolve each ON against the two immediate operands and check Boolean or unknown type. | A private descriptor maps visible output and relation-qualified names to typed input ordinals. Describe obtains derived labels and types without evaluating rows. Subsequent SELECT clauses bind to the completed FROM descriptor before pair evaluation. |
| Prepare named keys | In USING order, resolve each key to exactly one visible column on each side and validate equality domains. For NATURAL, take the common visible names in left schema order. Repeated USING names, a missing USING name or an ambiguous common name fail during description. | The join has ordered pairs of typed equality keys. A NATURAL join with no common names uses TRUE for each candidate pair and retains the NULL extension of its join mode. |
| Materialize | Evaluate each required source against the pinned view. Build joins in operand order using the already bound descriptors. Evaluate an independent derived SELECT once per traversal of its operand tree under the statement work and result bounds. An effective zero FETCH skips this transition after complete binding. | Match only TRUE. Emit each matching pair including duplicates. Extend an unmatched preserved left row with right NULLs, then emit unmatched preserved right rows in right encounter order with left NULLs after processing the left input. Either input may be empty. |
| Return | All checks and final SELECT evaluation succeed. | Deliver owned rows and result labels. An explicit ORDER BY governs final delivery order. |
| Any | A syntax, binding, dependency, expression, allocation, checked size or work guard fails. | Return the first reached failure at the statement boundary, release private plans and rows, and preserve catalog state and earlier successful transaction operations. A writing transaction keeps its admitted read dependency prefix. |

See the [subquery model](sql-subqueries.md) for shared nested SELECT admission
and [read dependency ADR](../../adr/0041-relational-read-dependencies.md) for
snapshot authority. A failure during observation preserves that ADR's prefix
state. There are no joins that write tables, publish a catalog, retry, schedule
new workers or add storage I/O. Completion assumes the existing finite
allocation, input row reads and nested SELECT execution paths.

## Visible columns and matching

An ordinary ON or CROSS result presents visible left columns followed by
visible right columns. USING and NATURAL present merged key columns first in
key order, then the remaining left and right columns in operand column order.
A bare column and `*` use this visible schema. An exposed
operand qualifier and `qualifier.*` still refer to that operand's own column
names and values, including the original keys, with NULLs when that operand
is absent. The optional alias in `USING (...) AS alias` qualifies only the
merged keys. A catalog-table alias hides the original table spelling. A
derived SELECT exposes its own alias, labels and values. Its inner names do not
qualify outer references. Parentheses alone retain the enclosed qualification.
Duplicate qualifiers in the same scope and any column reference with multiple
matches fail. GROUP BY identity and qualified ORDER BY use resolved
ordinals under the existing grouping and ordering contracts.

Each named-key condition compares the original operand values through ordinary
typed equality. A NULL in any key cannot yield a match. A merged key takes the
left value for INNER and LEFT, the right value for RIGHT, and the first non-NULL
value for FULL. Equal-domain values preserve their scalar representation.
A BIGINT and DOUBLE pair compares without pre-rounding the BIGINT and exposes
a DOUBLE merged key. DECIMAL comparisons still require DECIMAL operands. An
untyped NULL from a derived result is compatible with the
opposite typed domain. Neither merging nor name resolution removes the source
slots needed for qualified reads. Descriptors have no physical uniqueness
claims and conservatively account for null extension. The ordinary SELECT
binding and evaluation paths continue to control projection, filters,
grouping, windows, ordering and pagination.

## Resource bounds and refinement

Admit at most 64 operand sources and 16 levels of table parentheses per SELECT
block. Retain the statement's token and expression bounds and its limit of
16 nested SELECTs and four nested SELECT levels. Each block with `S` sources
has at most `2S - 1` relation nodes. The parser saves a pending qualified join
only after admitting its left operand. It parses the right operand before
reading the saved join's condition, then restores the caller's contextual
condition state. Pending joins use `O(S)` private slots per block, shared
across that block's active parenthesis levels because each slot follows a
distinct leaf. A guard checks table parentheses before descending. With
`D <= 5` active SELECT blocks and `P <= 16` table parentheses per block,
table-reference parsing adds `O(D(P + 1))` call frames to the existing
expression frames. Binding, observation, materialization and destruction
follow the checked tree with `O(DS)` relation call frames. Private widths,
including hidden source slots and merged keys, are checked against 10,000
columns. A materialized
join stage admits 100,000 rows, one million cells and 64 MiB of typed payload.
Live prepared FROM plans share a 64 MiB byte allowance for their owned
projection labels and rewritten aliases. Debit name bytes before copying them,
keep one result-label owner, and release the allowance with its plan. The
ordinary SQL input and projection width limits bound temporary syntax and
per-name metadata. Exhaustion during binding returns a limit error before row
evaluation. Check extents and products
before allocation or traversal when applicable. For a known cartesian product,
including a no-key NATURAL join, check the exact output extent before
enumeration. If TEXT may be replicated, account for replicated byte extents
before copying. All stages charge the statement work counter for comparisons,
key evaluation, copied output cells and the downstream SELECT. A derived SELECT
uses the same work counter, parameters and catalog lifetime. A prepared FROM
plan retains the derived SELECT's bound result and expression metadata, and the
ordinary per-result limits govern its owned rows. Each operand tree traversal
evaluates its independent derived values once. A dependent ancestor can replay
a subtree containing an independent sibling. Each replay charges its ordinary
work and releases its rows, with no row cache between supplying frames.
LATERAL adds the supplying row to the prepared invocation. Joins materialize operands and stages before
final filters and pagination, including when a small final result would fit on
its own.

For dimensions L and R input rows, K key pairs, M emitted rows, C physical
output slots and B emitted payload bytes, an arbitrary condition can require
L times R evaluations plus its expression and compared-text costs. A bound
opposite-side column equality uses sorted right ordinals, stable by ordinal
within a tie, and binary search. A lexicographic K-key route can use the same
index. It needs O((R + L) log(R + 1) + M) tuple comparisons and O((R + L)K)
key checks, including empty inputs and excluding NULL keys. A comparison reads
up to K value pairs and their compared text prefixes. A cartesian byte preflight
visits each input cell once, independently of the product size. Output costs
O(MC + B). Sorting can reach the work limit at a comparison count that depends
on the native sorting schedule. Failed admission or an attempted fast route
has bounded cost and preserves the reference path's first error.

The index and optional outer match flags use O(R) auxiliary storage. An
ordinary candidate traversal needs only constant temporary row ordinals in
addition to its descriptors, flags and output. A depth-first evaluation retains
at most one completed sibling per ancestor plus the current inputs and
output. Retained row space is bounded by the sum of those admitted stage
extents and the expression subquery retention limits. A successful join
emission debits one work unit per physical output cell plus one per full
64 bytes of that cell's accounted payload. Across all stages and dependent
invocations, `W <= 10,000,000` shared work units therefore bound aggregate
join output to `W` copied cells and `64W` accounted payload bytes. Live storage
also includes bounded row blocks, derived SELECT results and temporary query
representations. The plan retains the descriptors of all source nodes for
its lifetime. With `N` such nodes, at most `N * 10,000` physical column slots
can be described, independently of admitted result size. A node with C physical
columns and Q exposed qualifiers requires O(C log(C+1) + Q log(Q+1)) name
comparisons to describe its schema and scopes, with each comparison bounded
by the compared identifier lengths. Expression and projection binding add
the traversal of their syntax, indexed name lookups and expanded slots. The
join adds no storage I/O beyond the underlying source and SELECT paths.

The [implementation](../../../src/execution/executor.cpp) refines column
identity with ordinal-keyed private columns, typed merged output, duplicate
multiplicity, pair encounter order and checked limits. The [common SQL
fixtures](../../../tests/sql_logic/common/relational-joins.slt) check explicit
rows for all join modes and mixed nested forms. The [property
oracle](../../../tests/property_tests.cpp) independently enumerates pairs
over nullable keys. [Rejection
fixtures](../../../tests/sql_logic/glifistore/relational-join-errors.slt)
and the [native integration suite](../../../tests/relational_integration_tests.cpp)
exercise name and type errors, alias widths and transaction read dependencies.
Streaming and reordered joins, wider native performance comparisons and
SQL:2023 qualification remain open.
