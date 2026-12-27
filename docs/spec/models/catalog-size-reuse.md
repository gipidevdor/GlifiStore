# Reuse of validated catalog extent

- Requirements GFS-ARCH-001, GFS-PERF-RSS-001 and GFS-MODEL-001.
- Authorities [catalog validation](catalog-count-validation.md), [client commit semantics](../client-semantics-v1.md) and [V3 publication](v3-public-sql-publication.md).

The logical catalog charge belongs to its exact catalog owner. A
private writer can retain the count with its candidate. Reads borrow
the catalog and preserve the witness. A write that cannot derive its
new charge completes the ordinary checked traversal before publishing
the candidate. Rejection preserves preceding private changes.

On commit, an unchanged base permits reuse of the recorded count.
A successor generation changes metadata but contributes the same
logical byte count. Consolidation preserves the schema and every
cell, so moving cells to the base keeps the count exact. A merge on
an advanced generation rechecks observations and recomputes the count
unless it qualifies for the point-edit rebase.

The V3 writer prepares checked page images under its own extent and
WAL limits after admitting the logical catalog. The caller publishes
the SQL catalog under the same writer authority after persistence
acknowledges the target. For a known retryable rejection it retains
the private candidate and restores provisional generation metadata.

## Extent edits and disjoint rebase

Let `C` be the logical cap and `e` the exact charge. Removing `r`
and adding `a` gives `E(e, r, a) = (e − r) + a`. Require
`e ≤ C`, `r ≤ e` and `a ≤ C − (e − r)` in that order. A cap
failure is distinct from an invalid witness. Append adds the new
charge, a point edit changes admitted cells and a deletion removes
the old charge. A checked miss leaves the charge unchanged.

For eligible transactions with point-only logical edits, let `b`, `t` and `l`
be the pinned, private and latest charges. After disjoint dependency
admission, unchanged tables cancel in `t − b`. Set `s = min(b, t)`
and evaluate `E(l, b − s, t − s)`. This leaves the latest unrelated
tables accounted for and uses constant work without signed arithmetic
or I/O. It cannot bypass the earlier statement-level checks.

The [transaction implementation](../../../src/core/database.cpp)
checks finite extent laws and prepares each operation before adopting
its witness. The [catalog tests](../../../tests/catalog_tests.cpp)
and [writer tests](../../../tests/concurrent_writer_tests.cpp)
exercise accepted and rejected candidates.
