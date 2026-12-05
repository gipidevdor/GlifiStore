# Default V2 catalog capacity

Requirements GFS-REFERENCE-CATALOG-001, GFS-SQL-001, GFS-STORAGE-001 and
GFS-MODEL-001. Decision [ADR 0042](../../adr/0042-default-v2-catalog-capacity.md).

## States and modes

A SQL mutation moves from admitted input through private statement preparation
and catalog validation to publication or rejection. Durable publication
continues through WAL preparation, sync, checkpoint and reopen. Recovery reads
only the extent admitted by the snapshot descriptor. Modes are memory,
durable V2 and offline V2 catalog validation. They share the catalog shape
bounds. Durable V2 also imposes the physical file bounds. SELECT borrows the
catalog generation and independently admits the work and result it produces.

## Guards and outcomes

| Transition | Guard and outcome |
| --- | --- |
| SQL input to private candidate | Use existing SQL shape, type, work and expression checks. Admit at most 1,000,000 stored rows in one table and 30,000,000 stored cells across the catalog. Check positive column width before division and check the existing count before subtracting. Every stored slot counts, including NULL. Reject append shapes exceeding the target table row bound or the catalog cell bound on that table alone after target binding and before evaluating VALUES. Check the combined cell count during catalog validation. |
| Candidate to validated catalog | Encode or account for at most 335,544,320 catalog bytes, including names and metadata. Check each extension against the remaining extent. Recheck global shape after merging table revisions. Keep the 1 MiB per TEXT value and 64 MiB retained TEXT staging per INSERT or UPDATE statement. |
| SQL query to result | Borrow up to the admitted stored input extent. Keep existing expression and work accounting. Bound materialized intermediates and results by the applicable 100,000 rows, 1,000,000 cells and 64 MiB ceilings. A scalar count or indexed lookup does not materialize the source table. Preserve fallback and first-error order when a specialization declines admission. |
| Validated catalog to durable checkpoint | Admit at most 20,480 payload pages of 16 KiB, preceded by two root pages. The maximum canonical main extent is 335,577,088 bytes and the maximum framed WAL extent is 335,872,160 bytes. Validate descriptors and offsets before allocation or I/O. Use the existing WAL sync, checkpoint sync and WAL retirement transitions. |
| Rejection or interruption | A checked statement rejection leaves preceding transaction statements visible under existing rules. A failed catalog admission does not publish. Existing I/O failure and recovery outcomes apply after WAL preparation. Reopen validates shape and extent before exposing a catalog. |

## Invariants and refinement

- Validated catalogs satisfy every independent bound. A table with 1,000,000
  rows and 30 non-null BIGINTs uses 270,000,000 cell bytes plus schema and
  catalog metadata. The row, cell and encoded byte guards admit that shape.
- Keep the GSCAT001, checkpoint and WAL field layouts and canonical byte
  rules. Full snapshots and patches share the same target extent bound.
  Complete new checkpoints replace both roots. A reader limited to the old
  extent rejects expanded descriptors. Downgrading an expanded database is
  outside the supported operation set.
- The stored shape alone cannot authorize a query allocation. Scalar and
  borrowed query paths retain their existing logical work charges and own
  only their output. The engine can reject a large join, sort or projection
  under the separate work or materialization guard.
- A complete codec pass takes time proportional to the rows, cells and
  encoded bytes traversed, plus existing key verification. It retains a
  bounded owning catalog and can retain an encoded image of up to 320 MiB.
  Incremental WAL preparation uses bounded frame windows. A full checkpoint
  can transfer an image-sized quantity to each file and synchronize both
  roots. Transaction snapshots can pin earlier owned data. These bounds
  give neither a process RSS guarantee nor a constant-cost reopen.

Exercise the normal SQL file path using admitted statements, a committed
million-row table, a returned scalar count and wide point result, rollback,
and revalidation after close and reopen. Exercise over-limit shape and byte
admission, diagnostics and the effects of malformed and incomplete V2
descriptors. Retain the existing recovery and race profiles.
