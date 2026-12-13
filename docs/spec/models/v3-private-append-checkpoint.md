# Reversible private V3 row appends

- Status **[I]** for the single-owner statement checkpoint.
- Requirements GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [private paged SQL](v3-private-paged-sql.md),
  [private SQL rows and offsets](v3-private-sql-rows.md), and
  [transaction append](transaction-append.md).

One transaction owns a checked private row file and its ordinal index.
The current row count, byte extent and last RowId determine its visible
prefix. One synchronous statement can hold a checkpoint of that prefix.
The checkpoint carries the logical row extent, count, previous offset
and identity, and a copy of the active partial index page when present.
The caller consumes a checkpoint only on its original owner. It discards
the checkpoint when the statement accepts the pending rows.

An identified row stream admits a fixed write page and a fixed read
window in addition to the active frame. Its logical extent is the
contiguous transferred prefix followed by the live bytes of the write
page. Offsets and frame checksums retain their existing meaning. Only
the current private owner may borrow the tail or a read window.

| Transfer state and guard | Action | Outcome |
| --- | --- | --- |
| Frame fits in the private write page | Copy the complete checksummed frame into the tail. | The logical extent advances without a native transfer. |
| Frame exceeds the remaining tail capacity | Transfer the previous tail as a unit. Retain the completed frame in the empty tail or directly transfer an oversized frame. | A failed transfer advances neither the affected prefix nor the frame offset. A retry can overwrite any unacknowledged bytes. |
| Read a checked frame | Read the logical tail directly or fault the reached physical window. Check length, identity and checksum after joining bytes across any boundary. | The same frame and checked successor coordinate are returned. |
| Restore an earlier checkpoint | Limit the transferred prefix to the restored extent and invalidate the read window. If the checkpoint still ends in the live tail, restrict that tail to the checkpoint. | No read or write is needed. A retained prefix remains readable even when its old tail has since been transferred. |

This refinement changes only transfer boundaries on the unlinked,
unpublished scratch file. It preserves the statement's semantic
validation order and the destination WAL protocol. For B encoded bytes,
sequential append and replay transfer O(B) bytes using O(B/P + 1)
page operations for page size P, plus direct transfers of oversized
frames. Arbitrary access can fault one window per reached page. No
operation transfers bytes beyond the current physical or logical
extent.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Private owner ready | Capture logical extent and metadata and borrow no public references. | One allocation-free checkpoint for this statement. |
| Pending append | Extend the row file and its ordinal index from the checkpoint boundary. Verify every typed frame and every offset. Preserve older sealed offset pages. | A longer private view or a recoverable failure. |
| Validation succeeds | Release the checkpoint and keep the appended prefix. | The transaction can read its prior and new rows from the same owner. |
| Validation fails or abandons the pending append | Restore logical extent, count, last identity, failure flag and partial index bytes. Invalidate cached pages at or beyond the restored first unsealed index block. | The previous prefix is readable again. Offset and row bounds exclude all discarded bytes. |

Restore performs no native reads, writes, resizes or descriptor operations.
If append acquired a previously unopened scratch handle, its owner may
keep it for the next append. Discarded physical suffixes remain unlinked
and within the same quota. A later append overwrites them from the admitted
logical end. The checkpoint retains at most one fixed-size offset page.
Rollback traverses at most the fixed resident prefix and cache windows.
An accepted append prepares only its new rows and the index pages it
finishes. There is no copy of an earlier successful batch.

Verify rollback from before first open, from the resident offset prefix,
from a partially filled page, and across sealed pages that a speculative
reader cached. A shorter replacement append must expose its exact new
bytes and identities, and retained rows must resolve through their old
coordinates after every rollback.
