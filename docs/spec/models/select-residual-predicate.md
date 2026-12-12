# Prepared SELECT predicate dispatch

- Requirements GFS-SQL-001, GFS-OPT-001 and GFS-DETERMINISM-001
- Authorities [borrowed SELECT input](borrowed-select-input.md),
  [bound ranges](bound-select-range.md), [row predicates](sql-row-predicates.md)
  and [temporal periods](sql-overlaps.md)

The states are Bound, Prepared, Visiting, Returned and Rejected. The ordinary
binder first checks the complete WHERE expression in source order. The
execution plan owns one strategy for the checked input and retains the
statement's AST, parameters, snapshot and work counter through use.

| State and guard | Transition and outcome |
| --- | --- |
| Bound, admitted scalar BIGINT route | Retain its existing point, pruning, count and parallel scan preparation. |
| Bound, admitted tuple, range, period or text route | Construct the one admitted matcher. If no matcher admits the shape, prepare the ordinary evaluator. Matchers traverse the same checked owner and can prepare text lazily. |
| Prepared, ordinary rows, grouped input or filtered count | Dispatch once at the scan boundary. Visit rows in the established encounter order. Apply existing charges before testing or appending each reached row. Preserve streaming stop and failure order. |
| Prepared, cardinality-only scan and both period operands fixed | Charge all visits required by the ordinary period predicate. Return the admitted row count when the fixed verdict is TRUE and zero otherwise. The admitted leaves have no per-row failure or dependence on input. |
| Visiting, failure | Stop at the same checked failure and discard the private statement result. |

Fixed period pairs are normalized once. Computed and duration expressions
retain ordinary evaluation. Only a fixed period in a cardinality-only scan
can bypass all row reads. Any resource failure still follows the active
statement contract. The cardinality shortcut has constant work and space
after binding, with no I/O. Other routes retain their scan and output bounds.
Selecting a matcher and dispatching each reached scan takes constant work
under the finite shape caps, independent of rows, output and participants.

Verify direct and ordinary forms for NULL, reversed bounds, lexical
ordering, streaming windows, user parameters and competing errors. Compare
exact counts for both ordinary and optimized sources with native Release
observations and a matched reference workload.
