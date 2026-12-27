# SQL row-value predicates

This refinement of GFS-SQL-001 uses the `row value predicand`, comparison,
range, membership, NULL and DISTINCT productions in the pinned
[SQL/Foundation grammar](../../../grammar/iso/sql-foundation-2023.bnf.xml).
The admitted row constructors contain at least two scalar expressions. The
predicate returns one SQL Boolean or UNKNOWN. A constructed row has scope only
as an operand of an admitted predicate.

The control states are `Shape`, `Typed`, `Evaluating`, `Comparing`,
`Returned` and `Rejected`. The initial state is `Shape`. The statement owns
the AST, its checked parameters and the transaction's visible input. The
modes are ordinary comparison, range, membership, null-safe comparison and
row NULL test.

| From / guard | Transition and outcome |
| --- | --- |
| `Shape`, comparison, BETWEEN, IN or DISTINCT with row operands | Check every constructor's degree and common width before binding the scalar operands. Degree is at least two and at most the table width cap, with the parser's existing expression node cap applying to the complete AST. |
| `Shape`, row IS NULL or IS NOT NULL | Admit one row and the parser's NULL marker. A nested constructor in a scalar component, a mixed scalar and row comparison or an unrelated scalar use of a row constructor rejects. |
| `Typed`, an admitted shape | Bind each component in source order using the existing scalar, grouping and aggregate permissions. Maintain the ordinary comparison domain for each position independently. Return the first binding or incompatible-type outcome. |
| `Typed`, eligible root WHERE comparison | Resolve two to four direct BIGINT column ordinals and retain each checked BIGINT constant or NULL. Admit only comparison and DISTINCT predicates whose opposite row consists of literals or parameters. Reverse the comparison direction if the columns are on the right. |
| `Evaluating`, bound BIGINT comparison | Charge the predicate, two tuple nodes and all component visits for the reached row before reading cells. The admitted leaves have no other checked failure. Use the fixed ordinal plan, borrowing the native integer span when available, and compare the required prefix in order. Only TRUE selects the row. |
| `Evaluating`, operands reach a complete row | Charge each row and component visit once. Resolve the whole left row before the next row. Borrow stable literals, parameters and cells. Keep computed or packed components in private slots. A row NULL test needs only one slot. |
| `Evaluating`, private TEXT retention | Charge bytes when a computed component becomes retained by a row. At most 64 MiB of retained computed TEXT is shared by the active nested row predicates in one evaluation context, plus any expression temporary before admission. Return that allowance when the row scratch is released. |
| `Comparing`, ordinary equality or inequality | A known unequal component decides the result even if another pair is UNKNOWN. Otherwise return UNKNOWN when any pair has NULL, or equality when all pairs agree. Apply inequality only to a determined result. |
| `Comparing`, ordered comparison or range | Compare corresponding components in order. The first nonzero scalar comparison or unknown pair decides the row ordering. Use both orderings for BETWEEN and preserve the asymmetric and symmetric three-valued outcomes. |
| `Comparing`, membership | Evaluate each candidate once in list order and reuse the tested row. Combine equality outcomes with three-valued OR. The negated form complements a determined result. Every candidate still executes its checked operands and comparisons. |
| `Comparing`, DISTINCT or NULL test | For DISTINCT, two NULL components agree and one NULL differs. For a NULL test, IS NULL requires every component to be NULL and IS NOT NULL requires every component to be non-NULL. A mixed row satisfies neither. |
| Any state, checked failure | Discard statement output and candidate mutation through the ordinary executor. Release private temporaries and restore any retained byte allowance. |

Binary and range modes finish evaluating all operands before comparing. IN
compares each complete candidate before visiting the next. The comparison
retains the scalar text surcharge for each compared non-NULL pair. Only a
decisive prefix may omit comparisons, and it cannot omit operand evaluation.
The IS NULL and IS NOT NULL modes visit all components even after a result is
known, preserving ordered scalar errors.

Let `D` be the degree, `K` the number of row operands including the tested
row and `B` the bytes inspected by required scalar comparisons. Syntax shape
checking takes O(K). Binding and evaluation take O(K D + B) work plus the
component expressions' existing bounds. Evaluation retains at most three
rows of scratch at a time, independently of `K`. Four or fewer components
use fixed inline slots. Wide rows use O(D) private slots, reused for list
candidates. A failure at shape admission adds no scratch allocation. There
is no copy of borrowed text, persistent storage, I/O or worker scheduling.
Ordered errors, nullable and heterogeneous domains and short row degrees
favor scalar control flow. TEXT pairs use the existing bounded comparison
path. Any new SIMD backend requires separate admission, exact refinement and
paired native evidence.

The root BIGINT plan costs O(D) binding work and O(D) fixed storage for
D at most four. Each input visits at most D integer cells with no expression
recursion, name lookup or temporary tuple allocation. A declined plan
adds at most four ordinal and constant checks after ordinary binding.
The charge of 3 + 2D preserves statement limits even when a decisive prefix
omits some physical reads. Immutable cells, checked ordinals and already
validated arguments make those reads free of intermediate diagnostics.
Computed fields, wide tuples and other domains use the ordinary route.

Verify equal and unequal later fields after NULL, lexicographic decisions
before and after NULL, mixed row NULL tests, null-safe equality, reversed and
nullable bounds, true/false/unknown membership, packed and consolidated
cells, incompatible corresponding types, width mismatch, late errors and
private mutation rollback.
