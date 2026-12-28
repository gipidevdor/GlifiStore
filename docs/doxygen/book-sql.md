# Chapter 3. SQL semantics and relational execution {#book_sql}

@ref book_client "← Chapter 2" · @ref book_contents "Book contents" · @ref book_storage "Chapter 4 →"

@tableofcontents

A SQL statement begins as a sequence of characters and acquires meaning through
lexical analysis, parsing, binding and typed relational evaluation. The laws of
these operations determine which physical work the engine can eliminate while
preserving the observable contract. The examples can be executed one statement
at a time using an in-memory database or a V3 file. The [client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md)
remains the detailed authority for the admitted language and its limits.

## 3.1 From grammar to a bound statement {#book_sql_frontend}

A grammar describes the structure of a statement. To execute it, the engine
must also establish value domains, resolve names, maintain ownership of the
inputs, enforce resource limits and order observable effects. GlifiStore
assigns each responsibility to a distinct stage of statement processing.

| Layer | Input and output | Implementation |
| --- | --- | --- |
| Lexical analysis | Source bytes to borrowed tokens with byte offsets and an end sentinel | `src/lexer/lexer.cpp`, @ref api_sql |
| Parsing | Tokens to an owning syntax tree for exactly one statement | `src/parser/parser.cpp`, `include/glifistore/sql/ast.hpp` |
| Source observation | Named base tables in written and nested expressions to an admitted dependency prefix | `src/core/database.cpp` |
| Binding | Current schema, qualifiers, AST and actual parameters to typed expressions and resolved slots | `src/execution/executor.cpp` |
| Execution | Bound descriptors and the retained input owner to an owned result or staged mutation | `src/execution/executor.cpp`, `src/execution/paged_table.cpp` |
| Publication | Successful private edit and dependency checks to a new committed generation | `src/core/database.cpp`, `src/core/paged_transaction.cpp` |

@image html book-sql-pipeline.svg "Figure 3.1. SQL input, syntax ownership, binding and guarded selection of an execution strategy."

[Open Figure 3.1 at full size](book-sql-pipeline.svg)

For admitted local scalar SELECT expressions, successful binding now retains
typed local column descriptors. The prepared executor can lower computed
projections and ordinary residual predicates to private ordinal reads. The
parsed statement remains immutable, and specialized access paths continue
to use its original shape. The [bound scalar model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/borrowed-select-input.md#execution-private-bound-scalar-roots)
defines the eligibility, ownership, work and first-failure bounds. A full
relational plan graph and cost-based optimizer remain planned.

### Language provenance and recognition

SQL:2023, with the selected published corrigenda, is the conformance target
(ADR 0002). `grammar/iso/sql-foundation-2023.bnf.xml` is the pinned official
SQL/Foundation source. `tools/sql_grammar_audit` audits it and imports a
versioned structural IR, preserving ordered productions and source byte spans.
The project's bounded subset is defined separately in `grammar/sql.ebnf`.
The C++23 compiler in `tools/grammar_compiler` generates recognition artifacts
used in verification alongside the handwritten runtime parser. Official grammar
lowering, full normative rule mapping and independent parser equivalence are
open obligations. See the [conformance plan](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/sql-conformance.md)
and [frontend and tooling model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/frontend-tooling.md).

The runtime lexer traverses the admitted input and records each lexeme with
its original byte offset. ASCII case folding applies to unquoted names. Quoted
names preserve their case, and the parser decodes a doubled delimiter into a
single delimiter in the owning abstract syntax tree (AST). The borrowed lexemes
remain valid for the lifetime of the SQL buffer.

For a token whose length equals that of an ASCII keyword, the parser folds
case, computes the exclusive OR of each byte pair and combines the differences
with bitwise OR. After `i` bytes, its accumulator equals zero if and only if
all `i` folded bytes agree with the keyword. Induction over the inspected
prefix proves equality without requiring a temporary string. For `B` source
bytes and `T` tokens, lexical analysis reads `O(B)` bytes and retains `O(T)`
token records. The lexer checks the token limit before insertion, and
geometrically bounded vector growth moves `O(T)` records over the entire scan.
Native whitespace and quotation scanners preserve the boundaries and
diagnostics of the scalar implementation. See the [token text model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/parser-token-text.md).

Expression parsing uses Pratt's method. A prefix establishes the first
operand, while infix binding powers determine which following operators can
attach at that level. Given `2 + 3 * 4`, multiplication binds within the right
operand of addition. The resulting tree, `+(2, *(3, 4))`, evaluates to 14.
Parenthesizing the addition in `(2 + 3) * 4` produces `*(+(2, 3), 4)`. Limits on
the number and height of expression nodes bound recursion, and the cursor
advances only over admitted token prefixes. The AST preserves operand order
and owns the names and literals needed during binding. Positional `?` markers
are numbered in encounter order across the statement, including nested SELECTs.

A one-entry syntax cache per thread can retain ASCII SQL text of up to 1 KiB,
or an eligible positional INSERT of up to 2 KiB containing at most 512 bare
markers. An exact match of the admitted input bytes permits reuse of the
immutable syntax, whose owner remains live throughout the borrow. Each call
binds the current sources and actual parameters anew. A statement that
succeeded against an earlier generation may therefore encounter a missing
name, a different operand type or another checked failure on a later call.
Bound descriptors belong to the invocation, whereas cached syntax can outlive it.

### Guarded execution and logical observations

SQL text, bound values and persistent bytes are untrusted inputs. The parser
can return a `syntax` error with a byte offset, and a recognized unavailable
feature may yield `unsupported`. Binding checks types, arity, nullability,
name scope and operation-specific domains. These checks also apply to a
zero-length result window. The native interface returns `Result<T>` with a
typed `ErrorCode`. Include `<glifistore/sql/diagnostics.hpp>` to use
@ref glifistore::sql::sqlstate. It maps `syntax` to `42601` and `unsupported`
to `0A000`. Other categories return an empty optional. Keep the native
code and transaction outcome for recovery. See @ref api_values.

An admitted operation can be modeled as a partial map on an owning context
`x`, which contains the statement, visible view, logical work budget and
private state. Its outcome is either `(value, remaining work, next state)` or
`(diagnostic, work prefix, next state)`. In the sequential composition
`B after A`, a successful invocation of `A(x)` supplies the input state of
`B`. If `A(x)` fails, composition terminates at that failure. This definition
makes checked work and the ordering of effects part of the mathematical
semantics of an operation.

For a physical strategy `S` refining an ordinary operation `F`, let `alpha`
map the concrete representation to its logical value and `obs` identify
visible effects. A valid refinement satisfies both of the following relations.

```
alpha(S(x)) = F(alpha(x))          for admitted successful execution
obs(S(x))   = obs(F(alpha(x)))     through the first shared logical failure
```

These observations include typed values, the result's row sequence wherever
specified, logical work charges, the first checked SQL error and the resulting
owner state. Allocation, worker admission and physical I/O have failure
boundaries defined by their respective components. When a speculative strategy
declines, its guards preserve the resources and state required by the ordinary
implementation before that implementation resumes. This refinement
criterion follows the [execution algebra](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/execution-algebra.md)
and [system composition model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/system-algebra.md).

## 3.2 A typed scalar algebra {#book_sql_scalars}

Each row contains typed alternatives of `Value` (see @ref api_values). The
binder admits an operator only over a suitable domain and determines its
result type. Separate checked storage codecs represent the same logical
values in bytes. During evaluation, direct column references use a resolved
ordinal and borrow from the owner that retains the representation.

| Domain | Representation and operative rules |
| --- | --- |
| BIGINT (`INTEGER`) | Signed 64-bit integer with checked addition, multiplication, division and unary sign. A mixed BIGINT/DOUBLE comparison avoids pre-rounding the integer. |
| DOUBLE PRECISION (`DOUBLE`, `REAL`) | Finite floating-point value. The evaluator rejects non-finite inputs and results. Approximate arithmetic retains its evaluation order. |
| DECIMAL (`DEC`, `NUMERIC`) | Signed coefficient bounded to 18 digits and scale 0–18. Column precision and scale are checked independently. Casts and assignments require exact representability. |
| TEXT (`VARCHAR`) | Owning bytes and declared byte limits. Direct comparison is bytewise. Pattern matching and text search validate the admitted UTF-8 domain. |
| BOOLEAN | FALSE or TRUE. Expressions can also produce SQL NULL. |
| DATE | Proleptic Gregorian date in years 0001–9999, represented by days from 1970-01-01. |
| TIME and TIMESTAMP | Civil microseconds with fractional precision 0–6. WITH TIME ZONE forms store normalized UTC coordinates and compare those coordinates. Named `AT TIME ZONE` conversion uses native macOS rules and rejects ambiguous or nonexistent civil times. |
| INTERVAL | Year-month intervals store signed months and day-time intervals store signed microseconds, subject to qualifier, leading-field and precision checks. Calendar month arithmetic clamps the day at the resulting month end. |
| SQL NULL | `std::monostate` in the owning value. Nullability and comparison policy are distinct from the ordinary scalar type. |

The [scalar representation contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/scalars-v1.md)
and [scalar evaluation model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-scalar-completion.md)
explain the admitted numeric operations, rounding, overflow and temporal
precision in detail. `src/types/scalars.cpp`, `src/execution/executor.cpp` and
`src/execution/temporal_arithmetic.hpp` implement these checked values and
operations.

### Exact DECIMAL comparison

Suppose `a = A * 10^(-s)` and `b = B * 10^(-t)`. Comparing these two decimal
values requires their exact rational order. For `s <= t`, express the finer
coefficient using signed integer division with remainder,
`B = q * 10^(t-s) + r`. If `A` and `q` differ, their order determines the
result because the residual fraction has magnitude less than one unit at
scale `s`. When `A = q`, the sign of `r` gives the order of `b` relative to
`a`. The argument also covers negative coefficients and avoids multiplication
of the coarser coefficient by a potentially large power of ten. For example,
1.20 and 1.2 compare equal, and each retains its declared scale when formatted.

Arithmetic over the same domain must preserve its coefficient bound.
Addition, subtraction and SUM align the operand scales and check that bound. Multiplication,
division and ROUND can discard fractional digits under their specified
scale rules, rounding to nearest with ties away from zero. The following calculation illustrates exact monetary arithmetic.

```sql
CREATE TABLE scalar_example (id BIGINT PRIMARY KEY);
INSERT INTO scalar_example VALUES (1);
SELECT CAST('12.30' AS DECIMAL(8,2)) + CAST('0.45' AS DECIMAL(8,2)) AS total
FROM scalar_example;
```

The result is 12.75 at scale two. Unadorned decimal-point literals have DOUBLE
semantics in the current parser, which is why the example uses explicit
DECIMAL casts. Representation, exact comparison and the complete 400-year
Gregorian cycle have native scalar tests. SQL tests exercise binding and
rejection of out-of-domain operations.

### SQL truth and NULL

The SQL truth domain forms the chain `F < U < T`, where `U` denotes UNKNOWN.
An ordinary comparison of operands whose order is undetermined yields that
verdict. On this chain, conjunction is minimum, disjunction is maximum, and
negation exchanges F and T while fixing U.

| x | y | x AND y | x OR y |
| --- | --- | --- | --- |
| F | F, U or T | F | y |
| U | F | F | U |
| U | U | U | U |
| U | T | U | T |
| T | F, U or T | y | T |

Minimum and maximum are associative and commutative on this finite chain.
For example, `min(x,min(y,z)) = min(min(x,y),z)` because both expressions
return the least of the three. TRUE is the identity for AND, and FALSE is the
identity for OR. Reversing the chain through NOT interchanges minimum and
maximum, which proves De Morgan's laws over all three verdicts. Compile-time
checks enumerate the implementation's finite comparison and Boolean domains.

The laws concern computed verdicts. Ordinary logical operators evaluate their
operands in source order, so equivalent truth tables can conceal differences
in the first checked error. Eager `AND`, for example, can encounter an error in
its second operand after its first has yielded FALSE. A `CASE` expression
binds every arm, evaluates the required tests in their defined order and
evaluates only the selected result. When no arm matches and ELSE is omitted,
the result is NULL.

A determined scalar comparison has a sign in `{-1, 0, +1}`. Each comparison
predicate tests membership of this sign in a subset. Equality uses `{0}`,
less-than uses `{-1}`, and inequality uses `{-1,+1}`. Exchanging the operands
negates the sign and correspondingly reflects the predicate. Ordinary
comparisons produce UNKNOWN in the presence of NULL. The explicit semantics
of `IS [NOT] DISTINCT FROM` give a total Boolean verdict, and sorting uses
its own NULL placement policy. WHERE, HAVING and JOIN ON select only TRUE.

Row comparisons extend scalar comparisons to fields in tuple order. For row
ordering, the first differing field decides the result unless an earlier
NULL has made that order UNKNOWN. For equality, UNKNOWN persists until an
unequal field determines FALSE or the tuple is exhausted. The following
examples illustrate these rules.

| Expression | Result and reason |
| --- | --- |
| `ROW(NULL, 2) = ROW(1, 3)` | FALSE, because UNKNOWN AND FALSE is FALSE. |
| `ROW(NULL, 2) < ROW(1, 3)` | UNKNOWN, because the first order is undetermined. |
| `ROW(NULL, 2) IS NOT DISTINCT FROM ROW(NULL, 2)` | TRUE, because the null-safe policy deems both pairs equal. |
| `3 IN (1, NULL)` | UNKNOWN, since there is no TRUE witness and one comparison is UNKNOWN. |
| `3 NOT IN (1, NULL)` | UNKNOWN, unchanged under NOT. |

IN is an existential fold of equality. ANY/SOME and ALL over enumerated arrays
use the corresponding folds with identities FALSE and TRUE, respectively.
An empty array yields the identity. Ordinary IN value lists require at least
one candidate. The existential comparison is TRUE if any member is TRUE,
UNKNOWN if no member is TRUE and at least one is UNKNOWN, and FALSE in all
remaining cases. ALL is its dual. Eager candidate expressions preserve source
order and checked work even after the verdict becomes decisive. Membership
over an independent subquery can use its completed bag, checked sorted non-NULL
ordinals and a record of whether NULL occurs. Typed row comparisons, Boolean
tests, BETWEEN (including SYMMETRIC) and quantified comparisons share these laws.

### Additional scalar predicates

The parser and binder admit the following bounded forms on typed inputs.

| Form | Semantics and relevant cost |
| --- | --- |
| `LIKE` with optional `ESCAPE` | Case-sensitive UTF-8 character matching. `%` consumes a sequence and `_` consumes one scalar. Literal-island matching and mixed-pattern strategies have checked work caps. |
| `SIMILAR TO` with optional `ESCAPE` | Whole-subject pattern with alternatives, grouped repetition and bounded bracket sets. Pattern complexity and automaton states are capped. |
| `IS [NOT] JSON`, `JSON_EXISTS` | Check JSON syntax or test a literal strict path of named members and zero-based subscripts in a valid document. A path reaching the JSON null value is considered to exist. SQL NULL follows three-valued predicates. |
| `FULLTEXT_MATCH` | Every distinct search term must occur as a whole term in the UTF-8 document. ASCII letters are case-folded and accents are preserved. Empty query terms produce FALSE. |
| `OVERLAPS` | Normalize two periods on the same admitted datetime axis. Reversed ends order chronologically, equal ends form an instant, and adjacent nonempty periods that only touch are disjoint. |

These predicates inspect subject, pattern or document bytes under their
respective state and logical work bounds. Their scope is value-level
evaluation. Stored JSON, ARRAY and ROW types and full-text indexes remain
open features. See the [predicate models](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/structured-predicates.md),
[LIKE model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-like.md),
[SIMILAR TO model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-similar.md),
[text search model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-fulltext-match.md)
and [temporal models](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/temporal-operations.md).

## 3.3 Relations as bags and sequences {#book_sql_relations}

During physical execution, a relation `R` is represented as an ordered
sequence of row occurrences. Its logical bag assigns each row value `r` a
multiplicity `mu_R(r)` equal to its number of occurrences. SELECT ALL, the
default, preserves those multiplicities. Encounter order depends on the input
owner and the chosen traversal. ORDER BY specifies delivery order and leaves
the relative order of equal sort keys unspecified. A distinguishing key
therefore makes page membership predictable within a single snapshot.

A SELECT composes the following operators in logical evaluation order. The
binder first validates the required clauses, even when evaluation will reach
no rows.

| Operator | Mapping of row occurrences |
| --- | --- |
| FROM | Resolve a named relation, derived SELECT or joined operand tree. |
| WHERE | Retain a row occurrence exactly when the predicate equals TRUE. |
| GROUP BY and HAVING | Collect groups by bound key values and retain those whose HAVING predicate is TRUE. A global aggregate has one group even with empty input. |
| Ranking windows | Assign requested positions to filtered rows or surviving groups within partitions. |
| Projection | Evaluate scalar and aggregate expressions and form typed rows with the selected labels. |
| DISTINCT | Compare entire projected rows, treating NULLs as equivalent, and retain the first representative of each class. |
| ORDER BY | Order result rows lexicographically by projected column names or aliases (ascending, NULLS LAST by default). |
| OFFSET and FETCH | Clip an ordered candidate interval or apply the streaming window under its evaluation contract. |

For ungrouped relational projection `P`, multiplicity is given by
`mu_P(R)(v) = sum mu_R(r)` over every row `r` satisfying `P(r) = v`.
Under DISTINCT, a positive multiplicity becomes one and a zero multiplicity
remains zero. Duplicate elimination consequently requires an equivalence
relation over complete projected rows, including NULL values. The engine's
generic membership comparator orders typed tuples lexicographically under a
NULL equivalence policy. It retains the earliest representative in encounter
order and charges reached key comparisons and shared TEXT prefixes. Grouping
and ranking employ the same first-difference principle, with their own key
and representative policies.
See the [SELECT quantifier model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-select-quantifier.md).

### Joining occurrences

Given independently evaluated left and right operand bags `L` and `R`, an
INNER JOIN emits one row occurrence for each pair `(l,r)` whose join predicate
is TRUE. For an ordinary equijoin with compatible keys, the number of matching
pairs is

```
M = sum over non-NULL keys k of count_L(k) * count_R(k)
```

Equal-key pairs partition by key, and the pairs associated with each fixed
key form the Cartesian product of the two occurrence sets. This proves the
formula by summing their disjoint cardinalities. A LEFT join adds one
NULL-extended occurrence for each left row with zero matches. RIGHT applies
the symmetric rule, and FULL preserves unmatched occurrences on both sides.
CROSS JOIN has `|L| * |R|` possible rows, so the engine checks the product
before enumeration where the extent is known. A NATURAL JOIN with no common
names has a constantly TRUE predicate. USING and NATURAL compare keys by
typed equality and expose each merged key once, followed by the remaining
left and right columns. Qualified references can still address the original
key slots of each operand.

@image html book-sql-join.svg "Figure 3.2. Duplicate preservation and NULL extension for an ordered equality probe."

[Open Figure 3.2 at full size](book-sql-join.svg)

In the following example, key 7 matches twice and key 9 has no match. Execute
each CREATE and INSERT separately before running the SELECT.

```sql
CREATE TABLE join_left (lid BIGINT PRIMARY KEY, k BIGINT);
CREATE TABLE join_right (rid BIGINT PRIMARY KEY, k BIGINT);
INSERT INTO join_left VALUES (1, 7), (2, 9);
INSERT INTO join_right VALUES (10, 7), (11, 8), (12, 7);
SELECT l.lid, r.rid
FROM join_left AS l LEFT JOIN join_right AS r ON l.k = r.k
ORDER BY lid, rid;
```

| lid | rid |
| ---: | ---: |
| 1 | 10 |
| 1 | 12 |
| 2 | NULL |

A general join predicate can require up to `L * R` evaluations in the ordinary
candidate traversal. For eligible column equalities between the operands,
the executor sorts the right-hand ordinals by key, breaking ties by original
ordinal, and finds the equal range of each left key by binary search. This
eliminates visits to unrelated right-hand candidates while preserving match
order, duplicate multiplicity and the flags required for outer joins. With
operand cardinalities `L` and `R` and `J` accepted matching pairs, the strategy
performs `O((R+L) log(1+R) + J)` tuple comparisons, plus key reads and emission.
A tuple with `K` key components requires at most `K` field-pair comparisons,
with an additional cost proportional to the TEXT prefixes inspected. The
sorted index and right-hand match flags retain `O(R)` auxiliary coordinates.
For `M` emitted rows, including NULL extensions, width `C` and payload volume
`B`, ordinary stage emission costs `O(MC+B)`. Cartesian products with known
extents and known replicated value sizes must pass the applicable limits
before enumeration. Intermediate join admission precedes evaluation of
subsequent WHERE and FETCH clauses.

Binding named and derived sources resolves the entire operand tree and
retains projection labels, qualified slots and the scope of each operand.
LATERAL may capture columns from preceding operands and invoke its dependent
SELECT for each supplying row. The cost of the generic dependent stage
contains the sum of invocation costs over the supplying rows, as well as
join-predicate evaluation and output construction. A LEFT join supplies a
NULL extension when the right-hand invocation has no accepted match. RIGHT
and FULL reject a dependency on their own left operand.

Independent expression subqueries have separately bound scopes. Each syntax
occurrence is evaluated once when demanded. Scalar mode requires exactly one
result column. An empty result represents NULL, a single row supplies its
value, and multiple rows cause a cardinality error. EXISTS retains evidence of
presence, while membership retains the checked result and evidence of NULL
occurrences. A common snapshot, parameter sequence, work counter and limits
on nesting govern the entire statement. Every syntactically referenced table
contributes to a writing transaction's dependencies, including a reference
inside an unevaluated CASE arm. The [join model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/relational-joins.md),
[lateral model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-lateral.md)
and [subquery model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-subqueries.md)
define the binding and encounter order in these modes.

### Grouping and aggregates

A grouping key partitions the selected row occurrences into disjoint
equivalence classes, each containing exactly the occurrences with that key.
GROUP BY compares the bound keys, treating NULLs as equivalent, and retains
the first representative of each class. COUNT(*) counts occurrences,
COUNT(column) counts non-NULL values, and SUM, MIN and MAX ignore NULL. COUNT
returns zero on empty input, whereas SUM, MIN and MAX return NULL on empty
or all-NULL member sets. For equal extrema, the first representation is
preserved, so encounter order remains an observable property of the fold.

For a direct fixed-width aggregate whose result depends on each member's
value, evaluating `m` group members requires `m` reads in the absence of a
validated fold summary. A join or scan can sometimes establish cardinality
without decoding individual payload values. For example, an unfiltered COUNT
can follow the checked live directory's locator traversal. Further payload
expressions still demand their associated record or segment checks.
In memory, the group descriptor can borrow key cells and retain member
ordinals. For `G` distinct groups in `N` selected rows, a balanced grouping
tree uses `O(N log(1+G))` tuple comparisons and `O(N+G)` member and descriptor
coordinates in the ordinary member-materialization case. Specialized
cardinality-only strategies retain one count per group.
See [borrowed SELECT input](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/borrowed-select-input.md)
and [paged grouping](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-grouping.md).

Group membership is established before evaluating its aggregate expressions.
Consider the BIGINT sequence `(INT64_MAX, 1, -1)`. Its mathematical sum is
`INT64_MAX`, yet its second checked addition overflows. A correct accelerated
fold preserves that intermediate failure. The parallel exact BIGINT strategy
admits a contiguous range with `m` non-NULL values. Let `b` be the bitwise OR
of their unsigned magnitudes. Every magnitude is at most `b`, so for each
local prefix `j`, the triangle inequality gives

```
|sum of first j present values| <= j*b <= m*b = Q.
```

After safely establishing the product `Q`, let `s` be the signed subtotal of
all preceding ranges. A sufficient condition for every concatenated prefix
to fit in BIGINT is

```
INT64_MIN + Q <= s <= INT64_MAX - Q.
```

Each range can then contribute its exact unsigned modular subtotal, and the
caller advances `s` in logical range order. Presence counts distinguish an
all-NULL input from one whose sum is zero. When the conservative bound cannot
establish safety, as may occur with `INT64_MIN`, the caller waits for the
workers to complete and replays the ordinary checked fold. For `m` input
members and `p` bounded tasks, a successful proof requires `O(m+p)` scalar
work in addition to row lookup costs, and `O(p)` temporary range summaries.
A declined proof can incur one further ordinary traversal. See [parallel exact SUM](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/parallel-bigint-sum.md).

### Windows and ordering

ROW_NUMBER, RANK and DENSE_RANK operate on bound inline PARTITION BY and
ORDER BY keys. Within each partition, let `i` denote the one-based ordinal
in window sort order. Divide that ordered sequence into contiguous peer
groups of equivalent order keys. ROW_NUMBER is `i`, RANK is the ordinal of
the first peer in the current group, and DENSE_RANK is the one-based index
of the peer group itself. Each new partition resets all three. Ascending
key values `10, 10, 30, 30, 50` therefore produce the following ranks.

| Value | ROW_NUMBER | RANK | DENSE_RANK |
| ---: | ---: | ---: | ---: |
| 10 | 1 | 1 | 1 |
| 10 | 2 | 1 | 1 |
| 30 | 3 | 3 | 2 |
| 30 | 4 | 3 | 2 |
| 50 | 5 | 5 | 3 |

The increment between successive ordinary RANK values equals the cardinality
of the preceding peer group. The private rank owner uses encounter positions
to resolve ROW_NUMBER ties and excludes those positions when testing peer
equivalence. Projection retrieves ranks by their original encounter ordinal,
and the final ORDER BY governs delivery order. For `N` source rows, `M`
selected rows, `F` distinct function and specification pairs and `K` keys per
specification, each ordered specification needs `O(M log(1+M) K)` key visits,
plus TEXT comparison costs and a linear boundary pass. Identical
specifications share ordering. Retained ranks can require `O(MF)` space and
each sort uses `O(M)` temporary permutation coordinates. ROW_NUMBER with an
empty window specification can use encounter position directly. See the [ranking model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-ranking-windows.md).

For any resolved candidate interval `[b,e)` satisfying `b <= e`, the delivery
window is `[p,p+r)`, with endpoints computed as follows.

```
p = b + min(OFFSET, e-b)
r = min(FETCH, e-p)       when FETCH is present
r = e-p                  otherwise
```

Since `p <= e` and `r <= e-p`, the result lies within the candidate interval
and its endpoint cannot exceed the proven extent. The same argument covers
empty input, an exhausted offset and zero FETCH. Streaming unordered SELECT
ALL can omit projection of the rows skipped by OFFSET. DISTINCT requires
the projected identity of those rows to establish the correct multiplicity.
An ordered positive FETCH first accounts for candidate projections and their
required evaluations, including errors beyond the eventual page. Binding and
required parameter checks also precede a zero-FETCH result. See the [ordering model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/select-ordering.md).

## 3.4 Physical strategies and admitted cost {#book_sql_physical}

In memory, the borrowed logical input of a table consists of base ordinals
followed by live delta ordinals. Direct projection resolves each column ordinal
during binding, borrows its cell from the retained schema and row owner, settles
the original logical projection charge and transfers an owning value into the
result. File-backed evaluation binds to a checked retained epoch or a private
override. The V3 directory reader follows live RowIds and requests record and
segment pages when their contents are needed. It accounts for tombstones,
checks each reached locator against its table and epoch, and can decode into a
reusable owning row or a projected typed lane. Storage checks occur at the
corresponding demand boundary. See @ref book_storage and the
[V3 SQL source model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-table-read.md).

### Order witnesses and logical work

An in-memory unary BIGINT primary key permits an especially direct lookup
when its values form a dense ordered sequence. Suppose a checked immutable
row owner contains `N` strictly increasing integer keys `k[0], ..., k[N-1]`,
with `N > 0`. Each adjacent difference is at least one. If the total distance
between endpoints is exactly `N-1`, the sum of its `N-1` positive differences
attains its minimum. Consequently each difference is one, proving
`k[i] = k[0] + i` for every live ordinal. An eligible lookup of `x` obtains its
ordinal directly from the distance `x-k[0]` if that distance lies in range.
The implementation checks signed ordering and computes differences in the
checked unsigned domain. This establishes constant-time lookup without
constructing an auxiliary index.

A strictly monotone sequence with gaps supports binary search. An admitted
unordered key lookup can retain a sorted permutation of ordinals, each probe
reading the original row's key. Fragmentation adds the cost of translating
the live ordinal through the retained gap coordinates. The dense witness
belongs to the validated row-only owner. Other key shapes and incompatible
bases require ordinary evaluation or their own separately qualified strategies. See [memory primary-key lookup](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/memory-primary-key-lookup.md).

Consider a repeated query over an eligible monotone BIGINT key owner. The
following setup supplies a small instance, and the query uses two parameters
which the native API binds as BIGINT. Ordinary scanning evaluates both
comparisons and their AND expression on every reached row.

```sql
CREATE TABLE stock (id BIGINT PRIMARY KEY, quantity BIGINT NOT NULL);
INSERT INTO stock VALUES (10, 5), (11, 12), (12, 8), (13, 16), (14, 9), (15, 2);
SELECT id, quantity FROM stock
WHERE id >= ? AND id <= ?
ORDER BY id ASC OFFSET 2 ROWS FETCH NEXT 3 ROWS ONLY;
```

Binding 10 and 15 produces `(12, 8)`, `(13, 16)` and `(14, 9)`. Each evaluation
of the bound predicate costs seven logical visits, three for each comparison
and one for AND. Let `N` be the original row count, `M` the number of matches,
`C` the number of directly projected columns, `R` the returned row count
and `q(M)` the number of comparisons charged by the original sort. An
ordinary positive ordered window settles `7N + MC + q(M)` logical units when
sorting is reached. The accelerated strategy proves the contiguous candidate
interval from its endpoints, clips the window and settles the original charges,
including those for discarded candidate projections. Under a qualified native
libc++ comparison schedule, the observed comparator charge for the admitted
increasing BIGINT sequence follows this function whenever OFFSET leaves at
least one candidate.

| Candidate count `M` | `q(M)` |
| --- | ---: |
| `M < 24` | `max(M-1, 0)` |
| `24 <= M <= 128` | `2M+1` |
| `M > 128` | `2M+6` |

This law depends on the admitted compiler, SDK, library version and sort
implementation. The adapter checks these dependencies explicitly and selects
the ordinary evaluation path for incompatible builds. If OFFSET exhausts
the entire interval, there is no sort debit. The strategy checks logical work
arithmetic and resource bounds before altering the budget. Successful
in-memory access costs `O(log(1+N) + RC)` for monotone keys and `O(1+RC)`
with the dense-key witness, in addition to descriptor preparation and output
ownership. If shape or work admission declines, at most two bounded searches
and the shape checks precede ordinary evaluation. The [ordered BIGINT window model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/ordered-bigint-range-select.md)
retains the native comparison trace obligations. The analogous [TEXT interval model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/ordered-text-range-select.md)
includes key byte comparison, coordinate translation and length preflight.

Validated BIGINT column summaries permit a second form of proof using their
inclusive extrema and NULL-presence bits. For the predicate `WHERE x > u`,
if `max(x) <= u`, every non-NULL cell fails the comparison and NULL yields
UNKNOWN. The engine can settle the excluded base's logical predicate debit
and advance directly to the first live delta ordinal. The summary must belong
to the actual immutable column owner. Compound expressions and facts outside
the admitted single-comparison shape retain the ordinary route. See [column bounds](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/column-statistics-pruning.md).

### Paged sources, private intermediates and result owners

In V3, an admitted point-index hit verifies the row identity and key against
the directory and record or segment witness. An index miss may require a
traversal of all live rows to confirm absence. A checked TEXT absence interval
can establish the absence of another key within that interval for the exact
retained epoch and table. Complete eligible native construction or a successful
checked scan can establish count and extent witnesses for subsequent use.
Other admitted repeated reads can reuse checked metadata, completed counts
and exact narrow BIGINT windows. Each invocation binds its own parameters,
and reuse depends on the owner, query shape, bounds and available logical
work. Reopen and a new generation require their own checked authority. A
native key hit, initial absence confirmation, later reuse of an absence
witness and cold reopen therefore have distinct cost models.

The file executor applies ordinary scalar semantics and logical work charging
to private paged intermediates. Each relational operand or stage can retain
a bounded resident prefix, then promote its data to a private scratch owner
with checked frame coordinates. The stage model allows a resident prefix of
128 KiB. Promotion writes that prefix once, and the stage remains paged
thereafter. A reached row frame can contain owning TEXT values. Row and cell
borrows expire at their stipulated access boundary before scratch advances.
Optional owned resident rows across admitted durable relational queries
share a 4 MiB database pool, with up to 1 MiB per live statement. A claim
can be empty, in which case the same checked paged stage receives the
rows. The claim retires after all the associated row owners.

Eligible fixed-width named-source staging can retain signed cells in typed
private page spans. Compound BIGINT USING and NATURAL keys can use bounded
typed tuples with the same comparison and equality-run encounter order.
The admitted pure nonnullable equality-AND INNER JOIN checks the complete
ordinary predicate debit and exact emitted shape before choosing a sorted
tuple match. Declined shapes retain the ordinary evaluator.

Optional pair-coordinate storage for eligible independent named BIGINT joins
replaces `O(MC)` copied intermediate cells with `O(M)` packed coordinates.
Each coordinate refers to two immutable admitted source ordinals of at most
20 bits apiece. Dereferencing the coordinate supplies a cell from its original
owner or reconstructs the complete intermediate row as needed. Ordinary join output
shape, logical work and first SQL error remain checked at the same phase.
Scratch errors belong to the private physical transfer boundary.

For a blocking ORDER BY, the executor may retain projected rows or compact
BIGINT keys and native row ordinals in a paged permutation, then gather the
selected window. Grouping and ranking have their own private coordinate
owners. For `M` candidates, bounded comparison keys and a candidate payload
of `B` bytes, ordinary sorting requires `O(M log(1+M))` comparisons, each with
its corresponding key and TEXT-byte costs. Paged candidate storage can use
`O(B)` private scratch space plus `O(M)` coordinates. Bounded page windows
limit resident payload, and a comparison that misses the cache may require
independent row-frame reads. The owning API allocates and transfers the
emitted data.
The [paged result model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-statement-results.md)
and [paged JOIN model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-paged-joins.md)
cover promotion, compact admission, deferred physical errors, result order
and cleanup.

`query_pages` and `execute_pages` expose completed statements through
@ref glifistore::QueryPages. Each returned batch owns up to 256 rows subject to
a 2 MiB logical payload allowance. A larger admitted row is returned alone.
A successful empty optional signals completion. Statement-wide limits apply
before the reader is returned, and a checked transfer failure preserves its
current position.

### Parallel and native execution

Parallel execution is available for eligible resident scans, direct
fixed-width projections, COUNT, MIN/MAX and BIGINT SUM proofs, as well as
private write preparation and consolidation. Default thresholds include
32,768 inspected rows and 65,536 selected projection cells, subject to
operator-specific guards. The bounded worker schedule admits disjoint tasks
and counts the caller in `max_workers`, which automatically selects one to
eight participants or admits an explicit limit of up to sixteen. Operands
remain live until every accepted callback acknowledges completion. The caller
settles SQL work charges and orders their effects. If admission reports
`busy` before starting callbacks, the operation can use its serial path.
Large inputs, sparse groups, one-worker execution, busy fallback and partial
progress all have dedicated verification cases.

Native CPU kernels for admitted representations reside in `src/platform/`,
with scalar operation contracts defining their reference semantics. Private
opt-in Metal experiments measure filter, prepared count and ordering kernels
on bounded typed inputs. Their SQL dispatch and persistence qualification
remain open. See [default admission](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/default-parallel-admission.md)
and the [platform boundary](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/platform-boundary.md).

### Mutation and resource admission

CREATE TABLE assembles a private schema. A primary-key constraint binds an
ordered list of distinct referenced columns, each non-NULL and of an admitted
key type. INSERT VALUES checks shape and parameter values before installing a
private append. INSERT SELECT first evaluates the entire source on the transaction view,
including earlier edits, then stages an atomic positional append. The source
and the private destination can coexist in memory. UPDATE applies simultaneous assignments within each row by
first evaluating all expressions against the original row, then installing
the checked values in the candidate. DELETE identifies rows whose predicate
is TRUE and stages their removal. The statement adopts its prepared candidate
on success and discards its modifications on rejection, preserving earlier
successful statements of an explicit transaction. Eligible row and key
strategies can prepare fewer pages or detach fewer blocks while preserving
these outcomes.
Transaction commit performs publication through the one authority described
in @ref runtime_architecture. The [mutation staging model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/borrowed-select-input.md#private-mutation-staging-bounds-i)
sets out the separate catalog and statement bounds.

The following independent limits bound logical admission and charged work
across nested evaluation.

| Dimension | Bound |
| --- | ---: |
| SQL bytes, tokens, expression nodes/height | 1 MiB, 65,536, 8,192/128 |
| Relation sources per SELECT block, joined parentheses levels | 64, 16 |
| Nested SELECTs per statement, nested levels | 16, 4 |
| Catalog tables, live rows per table, cells, accounted bytes | 128, 1,000,000, 30,000,000, 320 MiB |
| Columns, expanded projections, ORDER BY keys | 10,000 each |
| TEXT per scalar or parameter | 1 MiB |
| Results, ordered candidates and applicable intermediate stages | 100,000 rows, 1,000,000 cells, 64 MiB payload |
| Shared statement work | 10,000,000 units |

The work meter accounts for evaluated expressions, reached comparison keys,
aggregate members, admitted output and other component charges. TEXT
comparisons account for potential shared prefixes, including one unit per
complete 64 bytes of the shorter operand at the appropriate boundary. Page
and locator requests, allocation and private scratch storage have their own
limits. Process residency is a separate measured quantity. A million
admitted rows can exhaust the work budget during evaluation of a complex
expression, while an eligible terminal COUNT of the same rows can return
one scalar. Physical reads eliminated by a proven witness may leave logical
work unchanged. Worst-case cost thus depends on query shape, selectivity,
key width, result size, source owner and input cardinality.

## 3.5 Empirical and mathematical verification {#book_sql_evidence}

The derivations in this chapter establish conditional properties of logical
operations. Verification addresses the corresponding implementation
obligations by checking that the C++23 execution paths establish and preserve
the declared invariants under their admitted modes and guards. Each executable
witness examines a specific observation of the engine. See @ref book_verification for the build and assurance
process and @ref performance for the broader measurement record.

| Obligation | Concrete executable witness |
| --- | --- |
| Scalar and Boolean laws, signed extremes and exact mixed scales | [Scalar tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/scalar_tests.cpp) enumerate the signs, UNKNOWN, Boolean and short row comparison domains, and check round trips and numeric and calendar limits. |
| Token offsets, owning AST, precedence, bounded input | [SQL tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/sql_tests.cpp) exercise malformed inputs, SQL shape and expression budgets, parser ownership, and generated-recognizer forms. |
| Join multiplicity, NULL extension, eager comparison and membership errors | [Property tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/property_tests.cpp) use independent oracles. [Relational integration tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/relational_integration_tests.cpp) compare typed results, repeated parameters, first diagnostics and transaction dependencies. |
| Exact grouping and aggregate results, candidate evaluation failure before slicing, and rank values | [Engine tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/engine_tests.cpp) and [conformance verification matrix](https://github.com/gipidevdor/GlifiStore/blob/main/docs/development/sql-logic-testing.md) include cross-feature SQL logic fixtures. |
| Equivalence of paged and ordinary evaluation, record faults and immutable epochs | [Public V3 database tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/v3_public_database_tests.cpp) and [catalog reader tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_catalog_reader_tests.cpp) compare typed queries and rejection at reached storage boundaries. |
| Parallel and native strategies | [Parallel tests](https://github.com/gipidevdor/GlifiStore/blob/main/tests/parallel_tests.cpp), the separate Metal tests and protected native performance invariants exercise admitted work, thresholds and ordinary controls. |

The integrated witness `combined_query` in
`tests/relational_integration_tests.cpp` composes several of these operations.
It joins events to hits, applies independent IN, quantified scalar and row
comparisons, JSON and full-text predicates, then assigns ranks within each
partition. Its first parameter pair, bucket 11 and the text query `west NORTH`,
produces the following expected sequence of typed values with labels
`event_id`, `hit_id` and `pos`.

| event_id | hit_id | pos |
| ---: | ---: | ---: |
| 1 | 70 | 1 |
| 1 | 72 | 2 |
| 2 | NULL | 3 |
| 3 | NULL | 1 |

The witness changes parameters, issues queries inside an explicit transaction
and confirms the continued validity of a previously returned owning result.
Related membership tests compare indexed subquery membership with eager
quantification over arrays in the presence of duplicates, NULLs, empty input
and competing arithmetic errors. Comparing typed values and diagnostics
exercises the observational refinement obligation.

A local functional replay of the worked DECIMAL, LEFT JOIN and parameterized
ordered-window examples used the archived accepted source identified in
Chapter 2. In both memory and V3 file mode, the DECIMAL expression yielded
12.75, the join returned the three predicted occurrences with the final NULL
extension, and binding 10 and 15 to the ordered range yielded the three
predicted rows. The [verification record](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/documentation-architecture-book-local-2026-12-22/README.md)
identifies the executable source and exact functional outcomes.

### Reading native observations

The preceding accepted campaign
`GFS-EVID-NATIVE-V3-NARROW-TEXT-DURABILITY-20261222` ran on Apple M4 arm64
with macOS 27.3 and Apple Clang 21.0.0. Its candidate source manifest is
`51e3268ae79d383585a694e017157423fc980a0d1f8ce437b350f2b143b03795`.
The [campaign record](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md)
contains native Release and AddressSanitizer/UndefinedBehaviorSanitizer
logs recording 113 passing tests each, a paired matrix of 355 independent
observations across 25 profiles, validation output and reproduction commands.
Its observations apply to the recorded source and environment.

The table below reproduces median operation latencies from the
[analytical and TEXT profiles](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/results.md).
The analytical profiles use 100,000 rows and three repetitions per operation.
The TEXT interval profile uses 10,000 rows and twenty repetitions. Measurements
refer to the durable delta layout and to three paired process observations
using equivalent operation definitions. Numeric values use decimal points in
place of the report's decimal commas. The reference column records the external
SQL engine under the same campaign configuration.

| Operation | Unit | Prior | Candidate | Reference |
| --- | --- | ---: | ---: | ---: |
| Full scan | ms | 11.076 | 11.038 | 11.026 |
| Unindexed sort | ms | 23.315 | 23.312 | 33.778 |
| JOIN with aggregation | ms | 29.599 | 29.407 | 23.481 |
| Three-table JOIN | µs | 135.625 | 137.875 | 43.125 |
| Ranking window | µs | 95.625 | 96.083 | 137.250 |
| TEXT key interval | ms | 3.023 | 0.071 | 0.018 |

Using these rounded values, the prior-to-candidate TEXT interval latency
ratio is approximately `3.023 / 0.071 = 42.6`, and the candidate-to-reference
latency ratio is `0.071 / 0.018 = 3.9`. The measurements of scanning, joining
and ranking demonstrate the workload dependence of observed performance.
The full report records consolidation, cold reopen, matched outcomes, memory,
process telemetry, paired ratios and their observed ranges. Those measurements
are required to interpret kernel, cache, setup, I/O and peak-memory costs at
their respective boundaries. The native performance invariants define the
applicable qualification tolerances. The next paired campaign, on build 26C91, additionally verifies the terminal
small-group JOIN topology proof and constructed operand range transfer. At
100,000 rows, grouped JOIN reaches 25.639 and 27.417 ms from 30.363 and
31.940 ms for delta and consolidated layouts versus 23.761 ms for the
reference. The [final campaign](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md)
retains the exact observations, oracle and resource boundaries.

The subsequent checked-source campaign applies complete inline TEXT
validation and typed index-node reuse under exact epoch ownership. In the
10,000-row delta profile, an absent TEXT key takes 1.625 µs versus 4.604 µs
for the reference. Nonindexed equality decreases from 2.826 to 0.951 ms
and LIKE from 3.386 to 1.696 ms. The bounded small-source witness improves
the 10,000-row three-relation JOIN from 73.146 to 56.729 µs in delta and
140.146 to 86.355 µs in consolidated against 20.688 µs for reference.
The [complete paired campaign](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md)
retains the measured residual gaps, resource counters and original first-error oracles.

## 3.6 Scope and next obligations {#book_sql_scope}

The implemented statement profile encompasses CREATE TABLE, INSERT VALUES, INSERT SELECT,
SELECT, UPDATE and DELETE. Query composition includes bounded joins, derived
SELECTs, lateral operands, independent expression subqueries, grouping, selected
aggregates, ranking, pagination, nonrecursive WITH lists with one use per definition
and binary UNION ALL over equally typed projections. Future increments include
foreign keys, duplicate-eliminating set operations, recursive and multiply
referenced common tables, correlated expression subqueries, named windows
and explicit frames, stored ARRAY, JSON and ROW types, and full-text indexes.
SQL:2023 Core qualification and independent formal refinement remain open. See the [SQL conformance plan](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/sql-conformance.md).

@ref book_client "← Chapter 2" · @ref book_contents "Book contents" · @ref book_storage "Chapter 4 →"
