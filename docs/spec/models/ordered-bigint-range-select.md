# Ordered BIGINT primary-key windows

- Status [I] locally verified refinement of [SELECT ordering](select-ordering.md).
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.

The ordinary binder, result ownership and transaction snapshot define the
reference. This route reads an interval of a single non-null BIGINT primary
key in the retained row sequence. The checked
ordered in-memory witness can admit an owner without a base segment. A
fixed-point file witness can admit the published row owner. A private
file owner can carry inherited layout metadata and is ineligible for that
witness. The [column refinement](column-primary-key-select.md) admits
the exact same window over a strictly increasing immutable base with an
empty delta.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary predicate, projection, order and window validation | Require a checked ordered row witness and direct fixed-width projections. Admit one ascending ORDER BY key on the same primary column for the existing one-sided inequality with positive FETCH. Also admit the two literal or parameter bounds of a [bound BIGINT conjunction](bound-select-range.md). For the conjunction, accept the same ascending order or streaming encounter order, with or without FETCH. Other shapes use ordinary traversal. |
| Admitted | Resolve each strict or inclusive endpoint against the checked signed key sequence. A dense key span maps the bound to its ordinal directly. A gapped sequence uses binary search. The endpoint ordinals give a single interval, with an empty interval for inverted bounds. |
| Bounded | Clip OFFSET and FETCH inside the interval. For ordered execution, check row, cell, byte and work guards for the full candidate extent. For streaming execution, check those guards for emitted rows and charge only the predicate prefix reference execution would reach. An unavailable exact sort charge or any failed admission check leaves the ordinary query to establish its original outcome and diagnostic. |
| Sliced | Charge each reached predicate. Ordered execution also charges every discarded candidate cell and the exact native comparator work. Project the retained rows through ordinary owning projection. Streaming execution keeps the original physical encounter order and pays no discarded projection or comparator work. |

The witnessed key is strictly increasing and cannot be NULL. ORDER BY
aliases resolve through the ordinary binder. The primary key is the
sole sort key, so tie order and the NULL option cannot change the
selected window. The owner remains live through bound lookup and output
construction. There is no I/O, allocation of an index, mutation or
worker dispatch in this route.

One predicate comparison charges three units per input row. The bound
conjunction charges seven, including SQL's evaluation of both operands. A
fulfilled streaming FETCH charges through its last emitted ordinal;
streaming exhaustion visits the full input, including a suffix with no
matches. Direct projection charges one per emitted cell. Ordered execution
also evaluates and charges discarded cells.
The existing cell cap and fixed-width schemas imply the byte cap.
No projected cell can introduce a data-dependent failure under its
already validated schema. The reference skips sorting when OFFSET
discards the full set. Otherwise the sort comparator charges once per
comparison of the single integer sort key. Its private counter cannot
interleave with statement evaluation. An insufficient balance declines
the route so the existing executor retains failure precedence. Bounds,
projection shape and checked work products settle before any change to the
private work counter or result. No wrapped signed arithmetic is needed for
extreme or inverted endpoints. With `N` input rows, `R` returned rows and
`C` direct projections, the interval costs `O(log N + RC)` time and `O(RC)`
owning output space, with constant auxiliary space and no I/O. A dense
witness reduces the lookup term to constant time. A declined attempt adds at
most two logarithmic lookups and one `O(C)` shape check before ordinary work.

## Exact sort work on the qualified native library

The platform adapter admits Apple arm64 Clang build `21000401` with
macOS SDK `270200` or `270300`, and build `21000503` with SDK
`270300`. Both require libc++ header version `220106`.
Debug hardening and unspecified-order randomization must be disabled.
The exact SDK admission is a checked dependency of the native comparison
strategy. The library's
`ranges::sort` uses non-branchless introsort for the owning Row
comparator. For a strictly increasing range, sizes below 24 use
`max(n-1, 0)` comparisons. At 24 through 128 rows, selecting the
middle pivot makes three comparisons. Above 128 rows, the four
already-ordered triples of the ninther make eight. The partition
scans the left and right segments with `n+1` comparisons and restores
the pivot. Both incomplete insertion sorts then finish with `n-3`
comparisons in total. The combined charges are therefore `2n+1` and
`2n+6`, respectively. The ordinary path remains available on other
native compiler, SDK and library combinations.

| Guard | Transition and refinement |
| --- | --- |
| The compiler, SDK and libc++ combination admits the known comparison schedule | The executor may select its qualified physical strategy. Preserve the ordinary comparison order, the work debit for each reached comparison, representative and tied-key order, and the same first checked failure. |
| A dependency differs | Select the ordinary executor. Physical admission takes constant time without I/O. |
| The compiler or SDK admission expands | Compare the transitive library sources and active compile choices for sorting and tree membership. Run actual native comparison traces, SQL boundary and failure cases, and paired Release controls before accepting the new combination. |

The admission is also shared by paged sort and ranking coordinates, bounded
sort windows, ordered join and subquery coordinates, DISTINCT membership,
and count-only GROUP BY. These routes retain their own storage and output
limits. The admission itself adds no retained state. The [paged result
model](v3-paged-statement-results.md), [group model](v3-paged-grouping.md)
and [DISTINCT model](sql-select-quantifier.md) define the corresponding
comparison and failure obligations.

Verification compares the counted ordinary comparator with the adapter
on the admitted native Row representation, including 23/24, 128/129
and full-cap cases. Paired query oracles cover ascending signed gaps,
both strictnesses, operand reversal, mixed fixed-width projections,
empty results, a clipped window, hidden/ambiguous key binding, large
unreturned results, and fallible expressions that retain the ordinary
projection path. Conjunction witnesses compare inclusive and exclusive
endpoints on dense and gapped owners, an exhausted offset, repeated
invocations sharing a work counter, nullable bounds, no FETCH, streaming
FETCH, private files and pinned predecessors. Native Release measurements
cover large ordered windows, small shapes and unsupported order.
