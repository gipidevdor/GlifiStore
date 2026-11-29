# Transaction handoff for fixed-width point updates

- Status: implemented
- Requirements: GFS-TX-001, GFS-TX-TABLE-001, GFS-PAGE-WAL-001, GFS-STORAGE-001
- Decisions: [ADR 0013](../../adr/0013-concurrent-table-writers.md),
  [ADR 0016](../../adr/0016-fixed-width-v2-point-update.md)
- Composition: [page WAL](incremental-page-wal.md), [catalog and transactions](engine-concurrency.md)

The file database remains the sole commit authority. A transaction owns its
candidate catalog and retains the published snapshot it began with. A successful
fixed-width point statement may attach a small edit descriptor to that candidate.
The descriptor binds a row ordinal, column ordinal, encoded payload offset and
old/new BIGINT values to the transaction's snapshot generation. No file or page
view is acquired while staging. The candidate shares [delta directories](delta-row-ownership.md),
then detaches the block containing the edited row.

The two preparation modes are the complete v2 encode and a fixed-width edit on
the existing v2 payload. Raw storage, memory databases and ineligible SQL use the existing complete path.
A file transaction with eligible prior point edits can use [bounded batches](fixed-width-point-batches.md).
The fixed-width SQL mode is admitted only by the reviewed catalog and expression
guards. Readers of either mode continue to retain immutable owning catalogs.

| Transition | Guard, action and outcome |
| --- | --- |
| visible → candidate with edit | File transaction has no working catalog, a single statement matches the fixed-width path, and its key and expression evaluate to an admitted row/value. Copy the visible catalog's table entries, detach the affected delta block and replace the checked cell. Install the descriptor after write-set admission. |
| visible → candidate without edit | Any ineligible shape uses the ordinary evaluator and complete catalog validation. A subsequent successful mutation outside the [point-batch contract](fixed-width-point-batches.md) replaces the descriptor with an ordinary candidate. Failed statements preserve the previous working owner and descriptor. |
| candidate → rejected | Under the commit mutex, check database health, observed table revisions and generation exhaustion before effects. Existing failure outcomes and terminal conflict rules apply. |
| candidate with edit → prepared edit | Current generation equals the transaction snapshot generation. Bind canonical little-endian replacements for catalog generation and the selected cell. Prepare the next immutable catalog publication before entering storage. |
| candidate → prepared complete | Catalog generations differ and dependency checks allow a merge, or the candidate has no edit. Encode the merged catalog and refresh its layout offsets. No earlier offset survives a merge as authority. Prepare catalog publication as before. |
| prepared → published | Perform the selected storage commit under the existing commit mutex. Only after successful WAL retirement publish the next catalog and terminate the transaction. Fixed-width layout metadata may be retained across the edit because byte lengths and primary-key order are preserved. |
| prepared → rejected or poisoned | A known pre-arm rejection restores catalog generation and table revision metadata and retains the working candidate for retry. A post-arm indeterminate failure poisons the database and terminates the transaction. Reopen reconstructs the v2 checkpoint independently of the in-memory descriptor. |

The file owner validates expected cached bytes and generation again before
arming. No staged pointer crosses a transaction lifetime or ownership transfer.
The selected storage path writes the same canonical v2 frame and root images
that full serialization would produce. Point SQL admission must preserve the
normal binder, affinity, error order and affected-row count for its admitted
shape. Unsupported expressions, missing key, ambiguous metadata and later
successful writes follow the existing execution path. Unknown memory limits and
native failures remain bounded by the enclosing transaction and storage models.

Verify exact reopen and equivalent complete encoding, a pinned earlier reader,
rollback, invalid assignment and expected bytes before WAL arm, the stale-offset
merge case, and an injected failure between WAL durability and retirement.
Measure statement staging independently of commit. Staging copies table entries,
the touched reference directory and at most one row block for this mode. Reopen
decodes the full catalog. Native sync timing and general indexed access are
separate obligations.
