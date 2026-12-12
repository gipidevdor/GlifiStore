# In-memory primary-key UPDATE [I]

- Requirements `GFS-TX-001` and `GFS-SQL-001`
- Authority [Transaction ownership](engine-concurrency.md) · [Delta rows](delta-row-ownership.md)

## States and modes

`Q = {Input, Bound, Located, Prepared, Rejected, Scalar}`. The planner borrows
one completely validated in-memory table and its current primary-key witness.
It accepts a delta-backed table, equality between its nonnull primary key
and a same-type or NULL literal or bound parameter, and assignments to
non-key columns. Either operand order is admitted. BIGINT, finite REAL and
BOOLEAN have a fixed evaluation charge. A TEXT equality is admitted when
the probe or the maximum declared key width is below 64 bytes, so each
comparison adds zero units beyond that fixed charge. A copied witness stays
valid only while its key ordinals, row order and values remain unchanged.
Absent proof, other layouts, different numeric domains, longer TEXT
comparisons, other predicates and key-changing assignments enter the
ordinary executor.

The [consolidated BIGINT refinement](consolidated-bigint-point-update.md)
shares this binder and work accounting for eligible fully consolidated tables.

All parameters are validated before predicate and assignment binding. The
planner reuses the ordinary binder in predicate-first and assignment order,
including lookup of target columns and duplicate-assignment rejection. It
must resolve at most one exact qualifying ordinal after binding. NULL has no
match. A missing key follows the same bind and parameter-count contract as a
hit and evaluates no assignment expression.

## Work and ownership

Each admitted predicate accounts for three logical expression steps per row.
For a hit, charge the prefix through that row, evaluate all assignment values
against the original row, charge the suffix, and check supplied parameter
count. A miss charges the complete predicate traversal before checking the
count. Reuse normal coercion, statement errors and replacement TEXT budget.
The fast route's lookup work is separate from the logical charge. Matched
values are detached and remain private through staging. No text payload from
an unchanged column needs copying by the planner.

The result distinguishes scalar execution, an exact miss and one prepared
hit. A hit returns ordered pairs of target ordinals and owning replacement
values with the exact old and replacement encoded cell byte totals. A single
assignment stores its cell inline and needs no duplicate-target lookup. A
statement with multiple assignments keeps the same ordered duplicate check
and owns a sequence of prepared cells. Both forms share target binding,
expression evaluation and coercion. A miss returns zero edits.
The already-validated table geometry, keys and unchanged cells remain
admitted. The caller applies the checked byte difference to the validated
catalog extent before editing a detached block and publishing through the
ordinary transaction authority. Any rejection exposes neither edited values
nor an updated extent. The ordinary SQL path counts no matches as a
successful write statement, including its table observation and commit
ordering. The caller preserves that behavior for an exact miss.

## Refinement obligations

Check hit and miss equality, reversed operands, NULL, unknown and duplicate
assignments, unused and missing parameters, RHS runtime errors, independent
assignment reads, unchanged keys, exact text extent growth and shrinkage,
previous successful statements, and pinned old snapshots. Exercise scalar
fallback with unsupported predicates and key-changing writes. Compare late
errors and work charging at prefix and suffix boundaries. The verified
contract covers a memory route and leaves file publication to its existing
owner.

Check that single-assignment results keep one owning cell and that a failed
multi-assignment preparation transfers no partial cell sequence.
Allocation failure in preparation returns `limit` even if the diagnostic
text cannot allocate.

The [engine regressions](../../../tests/engine_tests.cpp) exercise private
point edits and their ordinary public transaction boundary.
