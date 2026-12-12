# Parallel exact BIGINT sums

- Requirements GFS-PARALLEL-001, GFS-SQL-001 and GFS-DETERMINISM-001
- Authorities [SELECT counts](parallel-select-scans.md),
  [borrowed SELECT input](borrowed-select-input.md) and
  [consolidated BIGINT SUM](consolidated-bigint-sum.md)

A SELECT caller owns an ordered group of at most the checked table row limit and
borrows its immutable base, delta or materialized input through completion. The
admitted modes are a depth-checked direct BIGINT column and the existing direct
filtered BIGINT sum. A shaped dense column summary may settle the result first.
Only the existing SELECT scan option, row threshold and bounded executor admit
workers. Other numeric domains retain their original evaluation order.

| State and guard | Action and successor |
| --- | --- |
| `Bound`, the direct column is typed and the whole group's member charge fits, or the native filter's WHERE and SUM visits have settled and the maximal matching member charge fits | Choose contiguous positions in the original group order. The group supplies live row ordinals, including sparse and mixed layouts. The filtered mode uses the existing checked comparison on native cells. |
| `Bound`, insufficient worst-case member work, one participant, small input or an unavailable scheduler | Enter the original caller-side fold with its original budget and first checked error. |
| `Scanning`, total reads admitted | Each worker counts present or matching cells, adds their bit patterns modulo 2^64 and ORs the unsigned magnitudes into a private slot. NULLs are absent, and a matched zero remains present. |
| `Joined`, every ordered range passes its signed bound | Charge the members in aggregate at the original evaluation point and return its exact BIGINT or SQL NULL. Direct sums charge NULL members too. Filtered sums charge only matched members. |
| `Joined`, any range cannot prove all signed prefixes or any optional worker execution fails | Wait for all started work and discard its slots. Resume the original checked fold with the untouched member budget, preserving work-versus-overflow precedence. |

For `m` present cells and their bitwise-OR magnitude `b` in a range, every
local prefix has absolute value at most `m*b`. Compute the product only after
`b <= INT64_MAX/m`. If the preceding signed total `s` is between
`INT64_MIN+m*b` and `INT64_MAX-m*b`, each concatenated prefix, including the
range total, fits. The unsigned subtotal then determines the exact signed
range contribution. In particular, a range containing `INT64_MIN` may need
serial replay. A rejected proof never rejects a SQL query on its own.

Only the caller installs a result or changes a work budget. No callback sees
mutable SQL state. Group owners and capture lifetimes span task acknowledgment.
For `R` members, `B` native live runs and `P` tasks, work is `O(R + P)` plus
the input's existing row lookup cost (one lookup per live run in packed
contiguous mode, plus one per range that can start mid-run). Scratch is `O(P)`
fixed subtotals for `P <= 64`. On failed admission or proof there is at most
one original ordered traversal in addition to the speculative traversal.
There is no added retained storage or I/O. Verify sparse groups, mixed base
and delta, all-NULL and zero totals, both extrema, early overflow with later
compensation, exact work limits and one-worker or busy fallback.
