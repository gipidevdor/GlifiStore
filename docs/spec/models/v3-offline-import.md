# V2 to V3 offline catalog conversion [I]

- Authority [ADR 0031](../../adr/0031-verify-and-install-v3-import.md) · [Compatibility contract](../final-htap-integration.md#compatibility-and-acceptance)
- Requirement `GFS-FINAL-PAGED-HTAP-001`

## States and outcomes

`Q = {Input, SourceHeld, Building, Sealed, Comparing, Verified, Installing,
Installed, Rejected, Indeterminate}`, with `Q0 = {Input}`. The owner keeps
exclusive admission on the v2 file and sidecar from `SourceHeld` through
the terminal outcome. Only the explicit offline operation initiates these
transitions. Checks use the existing typed v2 source recovery and the v3
publication transition. The caller reserves the destination namespace for
the operation. All build, reopen and comparison work precedes publication.

| Transition | Guard and effect |
| --- | --- |
| Input to SourceHeld | Bind and recover the v2 source through a budgeted private copy. Preserve the source main and sidecar. |
| SourceHeld to Building | Create an owner-only private staging subdirectory of the destination directory. Retain the immutable source catalog. Use the source generation and a fresh nonzero v3 identity. |
| Building to Sealed | Write complete sequential v3 page images into the private main. Emit children before parents where the role permits and assign exact incarnations. Write the RootSet and identical anchors last, then synchronize the private main. A generation-zero source has two empty anchors. All writes before sealing address only the private file. |
| Sealed to Comparing | Close the private writer and reopen the same main with the regular v3 file owner. Inspect the expected anchor and the complete typed append-only catalog graph. |
| Comparing to Verified | Require exact logical table names, schemas, requested layouts, row order, stable identities, cell values and constraint/index witnesses. REAL compares its finite representation here, including signed zero. Require exact table and row counts. |
| Verified to Installed | Close the verification reader, keep the same stage and source ownership, then install using the [no-replace publication transition](v3-import-publication.md). Return the verified anchor. |
| Failure before installation | Return the checked error. Remove owned private files on scope exit and preserve the source and unpublished destination. |
| Failure after installation | Return `indeterminate` when directory synchronization cannot confirm publication. Preserve the target and the source. |

## Catalog mapping and bounds

The source's canonical table order issues fresh positive TableIds. For each
table, the durable schema begins at version 1. Its revision and each live row
version use the imported generation. The source presents its column base
rows in their logical order followed by the delta. That order issues fresh
positive RowIds. Conversion selects the v3 ROW representation for these
values. The table descriptor stores the original ROW, COLUMN or HYBRID
request independently of placement. Its row directory and primary index are
built bottom-up with typed keys and exact full lower fences. Overflow
descriptors retain their table, row and column owner. The catalog checkpoint
binds the name tree to the TableId high-water, which the comparison checks
against the assigned identities.

The source is bounded by the legacy admission limits. Stage bytes, schema
and row bytes, plus each next page and offset are checked. The staging
writer keeps no full data-page vector or WAL. Row packing retains at most
one row page's worth of inline records. Tree construction retains bounded
metadata sized by the admitted table row counts and checks deterministic
ordering before encoding. The comparison reader operates on one immutable
file and retains each expected source row only during comparison.

When a legacy base or delta stores native BIGINT keys, reserve one scalar
owner per packed key before making primary index entries. Each entry borrows
its boxed key from that stable reserve through sorting, leaf writes and
branch writes. The row encoder uses separate scratch that expires after each
row. Generic base and delta keys borrow their existing owners. Reservation
uses the admitted row count in each packed owner, so no adapter reference
can be invalidated while the index is being built.

## Invariants and refinement

The staged bytes use the existing V3 checked representation. The transition
does not publish live writes or change ordinary SQL admission. A new stage
has no earlier reader or recovery state and never reuses any physical
address. It can write page images before anchors without an active WAL,
since a named, checked database appears only after sealing, independent
verification and installation. Late failures discard only private owned
artifacts. Crashes can leave disposable private directories. Ordinary WAL
commit, recovery, mutation and snapshot ownership retain their own gates.

Native witnesses exercise exact reopen across source variants, column base
and delta rows, large names and keys, multiple pages, empty sources, quotas,
an occupied namespace, and a failure before sealing or after installation.
