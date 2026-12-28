# Disjoint equality window verification

Refines the [bounded INNER preview](execution-algebra.md) and its opt-in
recovery under skew. Use synchronous queries on independent in-memory and
file owners with window pruning explicitly enabled. The ordinary pair
oracle adds a final eager AND TRUE to the same total predicate. This
changes the expression work, so use it only away from work boundaries.
Exact work admission and a one-unit deficit require an unchanged logical
tree and a separate counter oracle.

For the exact debit use 384 rows on each side with three BIGINT columns
each. A 320-row class has tied endpoints and the remaining 64 rows per
side form a separate class with all left endpoints greater. At strict
greater-than, pay 384 left steps, seven units for every candidate and six
cells for each of the 4,096 surviving pairs. Fill the remaining allowance
with COUNT projections and constants in the in-memory compound ON test.
Require exact counts at admission and the execution limit one step later.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| One hot equality class of 320 rows per side with tied residuals | Compare strictly at the endpoint in both syntactic orientations. | All 102,400 hot pairs fail. Encounter order and each repeated accepted pair in later narrow classes match an independently listed ordered bag. |
| Empty and singleton windows, repeated signed extrema | Check the opposite strict relation and a disjoint interval. | Neither an unmatched key nor a repeated endpoint can create, hide or reorder a hit. |
| Selective suffix, ordered result window | Apply order and pagination to the final joined rows. | Identical projected cells and exact selected slice on both API owners. |
| Inclusive endpoint tie on the hot class | Retain every possible match and leave excessive output to the ordinary guarded route. | Same first intermediate admission error even if the outer filter discards all output. |
| Reached division by zero in projection | Preserve the first reached failure after the completed inner result. | Same diagnostic without leaked output. An ordinary query remains usable. |

Use declared non-null BIGINTs and row storage to keep the residual total.
SQL preparation and admission still apply to each call. Check only a bounded
number of small fixtures. With L and R rows the forced route may visit LR
pairs, reaching its first limit after a long prefix. The oracle above retains
only the short expected suffix, the finished answer or the first diagnosis.

Run the skew fixture once per owner as `join_windows_memory` and
`join_windows_durable` in the same integration executable. These cases and
the ordinary relational suite have independent 60-second deadlines and
the same quick, concurrency and integration labels. Each owns its scratch
directory. A dedicated invocation must complete the selected owner's checks
or fail on the first diagnostic. Reject unknown arguments. The split preserves
the pair count and oracle and keeps all three processes in the coverage inventory.

Observe strategy selection only inside the fault engine. Install a scoped
thread-local callback on the initiating thread. After admission and before
emission report the sum of retained window lengths exactly once. It must
neither throw nor reenter engine code. For a strict self join on 320 equal
rows with a single equality and one range comparison require zero visits
and no output with the switch on. With the switch off require ordinary
fallback and the same empty answer. Use independent memory and file owners.
A declined preview never reports admission. No observation survives the scope.
One bounded O(L) sum uses constant extra memory and no I/O.
Charge the actual intermediate limits, delivery, private scratch and ordinary
file reads per traversal. Native runtime and memory qualification remain open.
