# SELECT ordering model

- Requirement and modelling authority: GFS-SQL-001, GFS-MODEL-001 and
  [ADR 0004](../../adr/0004-operational-models.md).
- Runtime contract: [C++ API and SQL subset](../client-semantics-v1.md) and
  [frontend and execution](frontend-tooling.md).
- Status: prior contract reviewed before implementation. The bounded behavior is implemented.

## State and modes

`M = (Q, D, Σ, →, Q0, Inv, Out)` has `Q = {parse, bind, scan, sort, slice,
complete, rejected}`. `Q0 = {parse}` for a new SQL statement and `Q0 = {bind}`
for a valid parser-produced AST. `D` holds the existing SELECT AST, borrowed
catalog and parameters, requested key names, resolved projection indices, sort
directions and NULL placement, owned result rows and the execution counters.
The initial state has no resolved keys, result rows or outstanding work.

Ordering is an optional SELECT mode fixed by parsing. A present clause has one
or more scalar keys. This mode composes with plain and grouped SELECT and with
the presence or absence of OFFSET and FETCH. The same thread and synchronous
call own evaluation, ordering and slicing. The caller receives owned rows only
at completion. The only external observations are the normal SELECT result and
checked error classes. Existing allocation exceptions may still propagate.

The pinned SQL/Foundation BNF defines `order by clause`, `sort specification
list`, `sort specification`, `sort key`, `ordering specification` and `null
ordering`. Its `query expression` places ORDER BY before OFFSET and FETCH.
This implementation restricts `sort key` to a single unqualified identifier
per specification. It can name a projected column, a name expanded by `*`, or
an explicit projected alias. Alias replaces the underlying column name for
lookup on that projected item. An automatically generated expression label
does not participate. Multiple matches reject even if their values are equal.

## Guarded transitions

| From | Event and guard | Action and external outcome | Successor |
| --- | --- | --- | --- |
| `parse` | SELECT has `[ORDER BY name [ASC\|DESC] [NULLS FIRST\|LAST] [, ...]]` after its optional GROUP BY and before offset/fetch | Store owning names and directions, default to ASC and NULLS LAST. Contextual words retain their existing use as identifiers. Missing names, malformed modifiers, ordinals, sort-key expressions and trailing SQL reject with `syntax`. | `bind` or `rejected` |
| `bind` | Existing SELECT expressions and grouping validate. Ordered mode has 1 to 10,000 keys, each with exactly one matching explicit alias or projected column name | Resolve keys against the projections' visible names in written order. Excess keys return `limit`. Unknown, hidden or ambiguous names return `invalid_argument` even on empty input or zero FETCH. Count parameters still require a nonnegative BIGINT. | `scan`, `complete`, or `rejected` |
| `scan` | Zero FETCH was absent and each visited row passes WHERE, or each group has formed | In ordered mode project all candidate rows into the normal bounded owning result. In unordered mode keep the existing streaming offset and fetch. Grouping consumes the full selected input before candidate projection. | `scan`, `sort`, `complete`, or `rejected` |
| `sort` | Ordered mode has rows surviving OFFSET | Rearrange owned row handles in place, lexicographically by the resolved keys. Account for comparisons before calling the value comparator. Rows equivalent on every key have unspecified relative positions. | `slice` or `rejected` |
| `slice` | Sort succeeded, or OFFSET skips the complete candidate set | Drop the already ordered prefix and any suffix beyond FETCH. Bounded subtraction and a clamped length establish valid vector positions before converting indices. | `complete` |
| Any active state | Existing predicate, projection, result, work, or parameter guard fails | Return the checked error at the existing query boundary. Discard partial owned output while the borrowed catalog remains unchanged. Allocation exceptions follow that boundary's existing exceptional path. | `rejected` |

## Invariants and composition

| ID | Predicate and boundary | Establishment and preservation obligation |
| --- | --- | --- |
| FE-ORDER-1 | Each resolved key refers to exactly one eligible projection in the current SELECT. | Expand star once. Bind visible names of column expressions and explicit aliases, preserving the existing identifier-folding rules, independently of synthetic projection labels. |
| FE-ORDER-2 | Key ordering is lexicographic. NULL placement is independent of direction and two NULLs are equivalent at that key. | Non-NULL values reuse the engine's exact mixed numeric comparison, finite REAL, bytewise TEXT and BOOLEAN ordering. Apply reversal only for non-NULL unequal values. The comparator's successful returns must satisfy strict weak ordering under existing value invariants. |
| FE-ORDER-3 | A successful window is a contiguous slice of the ordered filtered rows or grouped results. | Ordering precedes offset/fetch. Tie order is left unspecified, so deterministic page membership requires keys that distinguish rows in the query's snapshot. Ordered zero FETCH still binds all keys without evaluating rows. Ordinary positive ordered FETCH evaluates every candidate projection, including projections outside the returned page. The [ordered BIGINT primary-key window](ordered-bigint-range-select.md) preserves the checked outcomes and logical charges for its admitted direct fixed-width projections. |
| FE-ORDER-4 | Query work is private until the Result is returned. | Resolve and retain only projection indices for sort. A comparator that exhausts its budget may leave the private row vector rearranged, still safe for destruction. SELECT does not change transaction or publication state. |

The refinement relates the parser's AST vector to the written key sequence, the
binder's indices to projection names, and the final vector to a permutation of
the evaluated candidate rows followed by the checked slice. Full SQL collation
behaviour and arbitrary malformed externally assembled ASTs remain outside the
supported relation.

### Shared comparison and window laws

Ranking, generic GROUP BY, DISTINCT and owning ORDER BY use a first-difference
comparison. Each call supplies an ordered sequence of coordinates and a
strategy for reading and comparing one coordinate. An equal coordinate
advances to its successor. The first unequal coordinate decides the result,
and the empty suffix is equivalent. Only visited coordinates incur work.

| State and guard | Transition and outcome |
| --- | --- |
| A bound grouping or DISTINCT coordinate is reached | Borrow both cells and charge the key visit and the shorter TEXT length in complete work units. A rejected charge ends the current operation before comparing values or reading another coordinate. |
| Both cells are TEXT | Compare the existing byte sequences directly. The resulting sign and equality are those of the ordinary value comparator, including embedded zero bytes. |
| At least one cell is outside TEXT | Apply the operation's scalar comparison. GROUP BY compares the admitted homogeneous column domain and DISTINCT retains exact BIGINT/DOUBLE comparison. Two NULL cells agree. |
| Tuple comparison completes | Grouping uses the comparison for membership and its existing representative order. DISTINCT retains the first representative. Ranking keeps its encounter-position tie break after comparing the coordinates, and omits that tie break when identifying peers. |

The comparison supplies the same equivalence classes for direct homogeneous
columns in GROUP BY, DISTINCT and ranking, regardless of sorting direction or
explicit NULL placement. The typed BIGINT grouping and ordering strategies
keep their specialized comparators and native comparison schedules. Each
generic comparison holds constant scratch space and reads at most its bound
coordinate count, plus the bytes examined in reached TEXT pairs. It adds no
allocation, scan or I/O. Verify the shared identity with multi-column keys,
NULLs, signed zero, long TEXT prefixes and embedded zero bytes across delta
and consolidated input.

A checked candidate interval `[b, e)` has at most `e - b` rows. The window
operator maps it to `[p, p + r)` with `p = b + min(OFFSET, e - b)` and
`r = min(FETCH, e - p)` when FETCH is present, otherwise `r = e - p`. This
arithmetic uses bounded conversions before ordinal addition. Owning sort and
compact gathering slice their candidate positions by this operator. Monotone
strategies slice input ordinals after resolving both interval endpoints. Only
an OFFSET that reaches `e` bypasses sort. A selected window never changes the
order of the rows it receives.

The BIGINT and TEXT monotone strategies enter window admission with a proven
interval, a predicate charge, a direct projection width and a proven count of
charged keys per sort comparison. Zero keys represents streaming. Admission
bounds projection work for every candidate in ordered mode and for emitted
rows in streaming mode. It then checks the exact qualified sort charge, or
zero when OFFSET exhausts the interval. The predicate strategy computes the
visited prefix for streaming FETCH. The projection strategy proves its typed
result byte limit. These proofs run before any allocation or work debit by the
monotone path. A declined proof leaves the ordinary executor in charge of all
diagnostics. The result names, order policy and candidate owners continue to
come from the ordinary binder and current snapshot.

The shared window and work admission cost constant time and space. The
first-difference comparison evaluates at most the key count, with each
coordinate charged before comparison. Strategy callbacks borrow only during
the call. This composition adds no owning state, I/O or worker dispatch, and
does not change typed access, native sort qualification or worker selection.

Window admission yields one immutable record for the output interval and
its reference work. The emitted interval must be contained in the
candidate interval before either extent is subtracted. Admission partitions
projection work into emitted cells and discarded cells. Their sum equals
the charged cell count. Streaming has zero discarded-cell and sort charges.
The exact sort charge is zero when OFFSET exhausts the interval. Sequential
checks of the remaining budget prove that the sum of predicate, emitted
cell, discarded cell and sort charges fits without overflow.

| Transition | BIGINT strategy | TEXT strategy |
| --- | --- | --- |
| Decline admission | Leave the budget and output untouched for the ordinary path. | Same, including a declined TEXT payload proof. |
| Admit all proofs | Charge predicate work and discarded cells. | Settle the total recorded work after the TEXT payload proof. |
| Emit the interval | Use ordinary owning projection to charge the emitted cells. Then charge the recorded sort work. | Materialize the direct projections against the settled record. |

Verify equivalent projections and error boundaries across ordinary, compact,
monotone BIGINT and monotone TEXT routes, with equal first keys, opposing
direction, NULL placement, empty intervals, exhausted offsets and short FETCH.

`Parser::select` owns the parsed specifications. `bind_sort_keys` resolves indices
from AST and catalog names while their owners are live. `ordered_before` reads
only bound indices from owning result rows, and `order_and_slice` applies the
window after sorting. The [local campaign](../../../engineering/evidence/roadmap-increment-2026-11-29/README.md)
records source correspondence and bounded witnesses. Formal refinement remains open.

### Unfiltered streaming windows

After binding and input selection, an ordinary SELECT with no WHERE or ORDER
BY visits rows in base-then-delta order. Each row before OFFSET is selected
and discarded before projection, with zero logical work and no reads of row
cells. The traversal can therefore advance directly to `min(offset, row_count)`
and clear the remaining offset. The admitted row extent bounds the conversion
to the native ordinal. If the ordinal is at the extent, the result has its
bound column names and no rows.

The transition is on the caller and follows any attempt at parallel projection
or input materialization. At the first surviving ordinal, the work budget,
owning result and remaining FETCH match the ordinary traversal's state.
Subsequent projection, allocation and result checks run in the same order.
The existing binding outcomes still precede traversal. Filtered, grouped and
ordered queries continue to use their existing window rules.

Verify base-then-delta cursors, offsets beyond input, both sides of the
projection error boundary, and positive FETCH. Measure a large skipped prefix
with a one-worker reference and an offset-zero control.

### Single scalar comparison

The comparison shared by ORDER BY and expression evaluation uses the sign
of one lexicographic variant comparison when a specialized comparison is
unnecessary. The negative, positive and zero signs correspond to the existing
less, greater and equivalent tests. Any unordered comparison keeps the prior
equivalent return since both relational tests were false. The admitted
DOUBLE domain is finite. Mixed BIGINT/DOUBLE use the existing exact comparison
before the variant route, and TEXT still uses its checked shared-prefix charge
and direct comparison. The logical work charge and sort comparison sequence
are unchanged. Witness with exact DECIMAL values of different declared
precision or scale, signed DOUBLE zero and existing mixed numeric cases.

### Wide name resolution

Shapes with fewer than 256 projected names or 32 requested keys resolve keys
by linear search. Other shapes prepare a local vector of projection ordinals ordered by their
borrowed names. The `bind` state then resolves each requested key in written
order by finding the first equal sorted name. The next sorted entry detects
ambiguity. A missing or duplicate name raises the same error at the same
requested key as linear resolution. Repeated sort specifications for a unique
name retain their full directions and sequence. Empty synthetic names remain
ineligible under parser-produced nonempty key names.

The name index retains no data beyond `bind_sort_keys`. Text lifetime is
provided by the same AST and catalog owners as the linear route. Bounds of
10,000 names and keys constrain the temporary ordinal count and apply before
lookup. For many keys the indexed route performs `O(P log P + K log P)` name
comparisons for `P` projected names and `K` requested keys. The refinement
preserves evaluation and sort work accounting. Verification compares the
lookups, first missing or ambiguous errors, and ordered results with the linear
route and measures small and wide shapes before selecting the crossover.

## Progress and limits

Candidate results use the existing 100,000-row, 1,000,000-cell and 64 MiB
accounted-byte caps before slicing. Sort stores key indices and reorders those
rows in place. A returned page can retain the candidate vector's capacity.
The [compact BIGINT window](compact-bigint-order-window.md) orders admitted
fixed-width candidates before constructing the requested rows.
Result caps do not estimate total process memory. Retaining evaluated output
once avoids reevaluating expressions during comparisons. Each examined sort key
consumes one unit of the existing 10-million-unit SELECT work budget. A TEXT
pair additionally consumes one unit per complete 64 bytes of the shorter text
as a conservative charge for scanning a shared prefix. An insufficient balance
returns `limit` before the comparison. Comparison counts depend on the standard
library's sort implementation. This bounds accounted work, not wall clock,
allocator overhead, catalog scan/materialization or aggregate grouping memory.

## Verification matrix

| Obligation | Planned witness | Residual obligation |
| --- | --- | --- |
| FE-ORDER-1 | Runtime/parser and generated-category syntax, contextual names, aliases, star, duplicate/hidden/synthetic names, malformed modifiers | Full standard and parser equivalence remain open. |
| FE-ORDER-2 | ASC/DESC, explicit and default NULL placement, TEXT/BOOLEAN comparison, tied first key and distinguishing secondary key | Representative cases do not prove comparator refinement. |
| FE-ORDER-3 | WHERE and grouping before ordered paging, offset and fetch on a pinned snapshot and on consolidated data, zero fetch validation, projection failure outside a nonempty ordered page | A total key alone does not preserve page membership as data changes across snapshots. |
| FE-ORDER-4 | Excess sort keys and exhausted sort work return errors without changing stored data | Total memory, comparator work across toolchains and I/O durability are separate contracts. |
