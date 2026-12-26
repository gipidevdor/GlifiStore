# ADR 0102 — Bounded primary erasure rebase

Status: Implemented, locally verified.

Extend the existing exact primary predicate witness to row-backed fixed-width
DELETE and mixed unchanged-key UPDATE/DELETE histories. Retain the original
identity of erased rows and distinguish original absence from a private miss
on an already erased key. Translate successful per-statement work bounds to
base cardinality, validate the original and latest hit/absence sets, and debit
exact checked row/cell/byte extents when rebasing the net edits. A grouped
structural union is admitted on one table, reusing the checked mixed sparse
writer. The [operational model](../spec/models/v3-bounded-erasure-rebase.md)
sets the admission, disjointness, lifetime, checked arithmetic and failure
obligations. No persistent field or recovery protocol changes.

The [paired native evidence](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/erasure-results.md) records 96 exact observations, all 48 candidate observations without conflict, and 100k eight-writer steady grouped COW throughput ratio 3.300 against the predecessor. The group-deferred boundary is measured separately. The compact checked metadata-only descriptor witness returns the ordinary terminal conflict for incompatible stale erasure.
