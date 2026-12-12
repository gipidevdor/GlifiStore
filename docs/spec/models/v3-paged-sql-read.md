# Paged SQL reads from a cold V3 checkpoint

- Status [I] implemented in the scoped default SQL path and locally verified.
- Requirements GFS-FINAL-PAGED-HTAP-001, GFS-SQL-001 and GFS-STORAGE-001.
- Decision [ADR 0052](../../adr/0052-v3-paged-sql-read.md).
- Lifecycle extension [durable SQL snapshots](v3-durable-sql-snapshots.md).
- Evidence [native cold SQL reads](../../../engineering/evidence/native-v3-paged-reads-local-2026-12-12/README.md).
- Composition [checked V3 file](v3-file-foundation.md),
  [row directory cursor](v3-row-cursor.md) and [SQL publication](v3-public-sql-publication.md).

The file and one checked root epoch own the cold catalog. Public open reads
the V3 envelope, completes redo when admitted, and checks catalog names,
descriptors and schemas. The data and index graph remains available for
checked fault-in. An explicit transaction can pin the same epoch with a
private handle. The first resident operation prepares the existing fully
checked SQL view of that epoch.

| State and guard | Action | Result |
| --- | --- | --- |
| Open an append-only V3 checkpoint | Validate the file and catalog metadata. Retain the checked root epoch and admit cold SQL entry. | The handle owns the catalog metadata of one checkpoint. |
| Begin on a cold handle | Serialize the file owner and capture the strong epoch owner. | The transaction has one checkpoint and no SQL row arrays. |
| SELECT with an admitted named-table plan on a paged view | Check handle health and serialize the file. Admit the bound parameter values before binding one table and its schema to the retained epoch. Prepare the ordinary SQL projections, WHERE and pagination. | The private scan or lookup owns one checked live row at a time. A transaction registers the ordinary table dependency. |
| Advance the scan | Walk stable live RowIds in encounter order. Charge checked page visits, read the exact slot and decode typed cells. Use the existing scalar SQL methods and result caps. | One private owned result row, a skipped row, end or the first checked failure. |
| A checked budget, decoder or SQL step rejects | Release the cursor and discard its accumulated result. | A terminal error with no partially published result. |
| A statement needs a resident operator | Under the same file lock, recover the full checked catalog using the existing recovery and prepare its immutable publication owner. Share the result through the epoch's original owner. | Failed recovery leaves the epoch available. Successful publication serves the current generation through the resident owner. Transactions already retaining the epoch can use that exact resident view if needed. |
| Another caller races the handoff | Recheck cold state under the file lock and acquire the published owner when it is ready. | One representation of the current logical generation participates in commits. |

Paged reads and recovery share the commit mutex. The epoch authorises only
the append-only root captured at admission. No commit runs until the existing
mutable SQL path acquires its validated owner. A transaction can read its old
pages after a newer commit. The SQL writer in this profile appends fresh
content and leaves the captured pages available. A resident transition for
an older transaction uses the checked owner originally published for its
epoch. A read reaches a descendant error when it faults that descendant.
V3 file open rejects a bad protected root or an invalid redo before
allowing SQL. Resident recovery verifies the entire catalog before its
owner can stage mutations.
Autocommit EXECUTE uses the ordinary transaction owner and its final health
check before returning a successful result.

The cursor binds a named row-backed table with the ordinary schema and owns
one traversal and a bounded row image. Descendant references must fit the
captured checkpoint and use their declared role. The default SQL cold
read limits allow `2^22` page requests and `2^22` directory visits.
Schema, row, expression work and result budgets govern their own boundaries.
At most 128 table references and the admitted names appear in open metadata.
For `P` pages reached, `V` bytes decoded and `K` result cells, the scan
pays for those pages, bytes and SQL evaluations. The input buffer occupies
one active row and one path of bounded frames plus bounded overflow reads.
An unfiltered COUNT follows only the directory and checks its observed
row count and cell extent. A qualified unary BIGINT lookup follows the
checked index and resolves the exact located row. Its guards prove the
entire logical charge fits before skipping the scalar scan. The row
directory remains authoritative when the checked index path reports an
absent key. The public API accumulates admitted result cells
separately. A short FETCH stops at its last result. Open retains no SQL
record arrays before a resident operation.

Verify a known table, absent table, empty checkpoint, late corrupted
descendant, short FETCH that avoids that descendant, first reached failure,
typed projection and predicate parity, and a valid cold-to-resident writer
transition. Verify QUERY, autocommit EXECUTE and an explicit reader retained
through a competing commit. Paged writes, durable column segments and
blocking operators retain their separate obligations in the final
integration model.
