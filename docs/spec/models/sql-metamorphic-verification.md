# SQL metamorphic verification

- Requirements `GFS-SQL-001`, `GFS-FINAL-PAGED-HTAP-001`.
- Composition [system algebra](system-algebra.md), [paged SELECT](v3-paged-select-execution.md),
  [SQL joins](relational-joins.md), and [assurance](../../assurance.md).

A bounded deterministic fixture uses nullable, signed BIGINT values, a
unique row identity, and a small dimension with unique join keys. Predicates
are total under the admitted types and values. The oracle evaluates SQL
three-valued predicate partitioning through independently issued statements:
for the same retained input, `P`, `NOT (P)` and `(P) IS NULL` partition the
original bag. Every row identity must occur exactly once across the three
partitions, and its projected values must agree with the original bag.
The count of true predicate rows must also equal the sum of unfiltered
`CASE WHEN P THEN 1 ELSE 0 END` projections, computed in the test in C++.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Deterministic reference input | Populate the exact fixture through the ordinary SQL interface, then read the unfiltered projection. | Checked reference bag with unique projected identity. |
| A total admitted predicate | Independently execute its three filtered projections. Compare the sorted union, including duplicates and NULLs, against the original bag. | Exact bag equivalence or a reproducible failing predicate and phase. |
| Same predicate and source | Independently read filtered COUNT and unfiltered CASE projection. Sum CASE values with bounded arithmetic in the test. | Exact truth-count equivalence. |
| Durable layout transition and reopen | Repeat the same complete oracle on the same logical rows. Also compare the independently obtained unfiltered bags with the original. | Logical invariance across delta, consolidation and reopen, or a failing phase. |

The fixture includes an outer join with at most one dimension match per
fact so the fact identity remains a unique ordering witness. It checks
unmatched and nullable join values. It includes a zero-row control and a
source large enough to cross compact row and directory processing windows.
The predicate choices and input generator are fixed and deterministic; all
test-owned database files live under one disposable scratch directory.
No timing, probabilistic success criterion, fallible expression evaluation
order or SQL limit-boundary equivalence is inferred from this oracle. Existing
first-error, work, fault and race tests remain separate witnesses.
