# Ordered BIGINT primary-key windows

- Status [I] locally verified refinement of [SELECT ordering](select-ordering.md).
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.

The ordinary binder, result ownership and transaction snapshot define the
reference. This route reads an ascending suffix or prefix of a single
non-null BIGINT primary key in the retained row sequence. The checked
ordered in-memory witness can admit an owner without a base segment. A
fixed-point file witness can admit the published row owner. A private
file owner can carry inherited layout metadata and is ineligible for that
witness. The [column refinement](column-primary-key-select.md) admits
the exact same window over a strictly increasing immutable base with an
empty delta.

| State and guard | Transition and outcome |
| --- | --- |
| Bound after ordinary predicate, projection, order and window validation | Admit an ordinary positive FETCH with one ascending ORDER BY key that resolves to the same primary column as a simple bound BIGINT `<`, `<=`, `>` or `>=` predicate. Require a checked ordered row witness and direct fixed-width projections. Other shapes use ordinary traversal. |
| Admitted | Binary search the checked signed key sequence for the strict or inclusive endpoint. The comparison determines a single physical interval. Calculate the full candidate count before slicing. |
| Bounded | Check the reference row, cell, byte and work guards for all candidates. Clip OFFSET and FETCH inside the interval. An unavailable exact sort charge or any failed admission check leaves the ordinary query to establish its original outcome and diagnostic. |
| Sliced | Charge all predicates, every discarded candidate cell and the result cells produced by ordinary projection. Return only the owned rows inside the clipped window, in ascending order. Charge the exact reference sort work before returning. |

The witnessed key is strictly increasing and cannot be NULL. ORDER BY
aliases resolve through the ordinary binder. The primary key is the
sole sort key, so tie order and the NULL option cannot change the
selected window. The owner remains live through bound lookup and output
construction. There is no I/O, allocation of an index, mutation or
worker dispatch in this route.

One predicate comparison charges three units per input row. Direct
projection charges one per candidate cell, even for discarded rows.
The existing cell cap and fixed-width schemas imply the byte cap.
No projected cell can introduce a data-dependent failure under its
already validated schema. The reference skips sorting when OFFSET
discards the full set. Otherwise the sort comparator charges once per
comparison of the single integer sort key. Its private counter cannot
interleave with statement evaluation. An insufficient balance declines
the route so the existing executor retains failure precedence.

## Exact sort work on the qualified native library

The platform adapter admits only the reviewed Apple arm64 Clang build
`21000401` with macOS SDK 27.2 and libc++ headers `220106`, with debug
hardening and range randomization disabled. The library's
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

Verification compares the counted ordinary comparator with the adapter
on the admitted native Row representation, including 23/24, 128/129
and full-cap cases. Paired query oracles cover ascending signed gaps,
both strictnesses, operand reversal, mixed fixed-width projections,
empty results, a clipped window, hidden/ambiguous key binding, large
unreturned results, and fallible expressions that retain the ordinary
projection path. Native Release measurements cover large ordered
windows, small shapes and an unsupported order.
