# Ordered TEXT primary-key windows

- Status [I]. Local verification is tracked separately.
- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-MODEL-001.
- Authority [SELECT ordering](select-ordering.md), [bound ranges](bound-select-range.md) and [ordered BIGINT windows](ordered-bigint-range-select.md).

The reference is the ordinary ordered SELECT over the same immutable row
owner. An eligible input has one checked strictly increasing TEXT primary-key
sequence in delta encounter order. The sequence can be unary or a composite
with at most the inline row degree. Its key is non-null and uses the existing
bytewise TEXT comparison. A declared or retained order belongs to the actual
table and live row extent, including when a transaction pins a predecessor.

| State and guard | Transition and outcome |
| --- | --- |
| `Bound`, ordinary SELECT binding has succeeded | Admit a conjunction of exactly one constant equality on each left-hand primary-key member and a lower and upper inequality on the final member. A unary key needs only the two bounds. Accept direct columns and exact non-null TEXT constants or parameters in either operand order. Other shapes use `Fallback`. |
| `Admitted`, ascending order on the final member | The preceding sort keys, if any, are equality-constrained primary-key members. Admit direct owning projections without correlation. Preserve additional trailing sort keys because the comparison always reaches a strict ordering before them. If the order has no strict member or uses descending order on that member, use `Fallback`. |
| `Admitted`, base and delta prerequisites hold | Search each endpoint through the checked lexicographic row order. Use the prefix equalities as leading components in both searches. The difference between the two resulting ordinals gives the contiguous candidate interval. Inverted bounds give an empty interval. |
| `Window`, all accounting checks pass | Clip OFFSET and FETCH, check the candidate row, cell and byte limits for the full candidate interval and prove comparator work on the qualified native library. Charge the exact original predicate, projection and sort debits before owning the clipped result. |
| Any failed guard or proof | Enter `Fallback` without allocating rows or modifying statement work. The ordinary route determines the result or the first rejected guard. |

The [key comparison fold](key-comparison-conjunction.md) checks each leaf's
operands and relation before preparing the interval.
The admitted conjunction evaluates both sides and charges `4L - 1` units per
row for `L` comparison leaves. A constant shorter than 64 bytes or a checked
schema bound on the corresponding TEXT field ensures a zero additional text
debit. All candidates would be evaluated before the original ordered sort,
including those discarded by pagination. Direct projections cost one unit per
cell. Admission sums their actual typed bytes when the declared extent does
not suffice to prove the byte cap. It also checks the actual length of every
varying sort key if the schema does not establish that it is shorter than 64
bytes. The preceding equalities promise bytewise equality among the
candidate prefix keys. Every qualified comparator therefore incurs one
unit per key through the first strict member. Offset exhaustion bypasses sort
as in the ordinary route. This proof excludes lateral TEXT copy charges,
permuted key orders, joins, grouping, DISTINCT and ranking. The route makes
no data-dependent projection or ordering error after the proof succeeds.

For `N` live delta rows, `D` key components, `K` input TEXT bytes inspected by
the bound comparisons, `M` matched rows, `P` sort columns, `W` projection
columns, `R` returned rows and `S` output TEXT bytes, the route uses two
binary searches. Admission checks at most `O(D² + PD + W)` fields before the
searches, with a fixed inline degree and bounded column names. The
lookup compares `O(D log(1+N))` cells and inspects `K` bytes. For `G`
retained deletion boundaries, a random logical row borrow costs
`O(1 + log(1+G))` in the worst case and takes constant time before the
first gap. The cost applies to endpoint searches, preflight and output.
Sorted-key length and byte-cap preflight use at most `O(MW)` cell access and
unsliced windows have `M = R`. This work is required when the original caps
include discarded projections. When schema sizes suffice, the byte proof
needs only `O(W)` work and neither scan of matched rows is required for
bounded-width sort keys. Output uses `O(RW + S)` time and owning storage.
The parser and predicate scratch are fixed by the admitted inline degree.
A declined attempt adds at most the two searches and bounded accounting up
to the point where it detects an insufficient limit. No file I/O, native
workers, temporary result rows or retained index are added.

Verify unary and composite exact ordered outputs, reversed operands,
strict endpoints, repeated leading keys, inverted and empty windows, long
TEXT and embedded NUL, key and payload projections, pagination and pinned
previous generations. Compare limit and failure precedence with a logically
equivalent generic predicate on both memory and reopened file owners.
