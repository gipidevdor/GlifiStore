# V3 SQL catalog publication

- Status [I] implemented and locally verified on macOS arm64.
- Requirement GFS-STORAGE-001.
- Evidence [native public SQL cutover](../../../engineering/evidence/native-v3-sql-cutover-local-2026-12-11/README.md).
- Decision [ADR 0048](../../adr/0048-v3-sql-cutover.md).
- Composition [V3 file](v3-file-foundation.md), [catalog identity](v3-catalog-identity.md),
  [table descriptor](v3-table-descriptor.md) and [typed row values](v3-row-values.md).

The database commit mutex serializes preparation and publication for one live
V3 file. The caller supplies its already validated logical successor catalog
and exact written table names. It has checked statement and dependency order,
row constraints, stable RowIds and required logical quotas. The planner borrows
the candidate for preparation and owns the resulting pages from then on.
The durable file supplies the base anchor, table identities, immutable schemas
and allocation limits. It retains the previous generation until WAL admission
and publication complete.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Healthy file and next logical generation | Read the bounded catalog metadata. Match candidate names and the write set before reading changed row values. Reserve new TableIds in catalog order. | Private admitted plan or definite error. |
| Changed existing table | Retain its TableId and checked schema reference. Emit the candidate live RowIds in strict order, each with a checked native typed record. Build its row directory and unary key index. | Private successor descriptor. |
| Unchanged table | Retain the current descriptor, schema and descendants. | No row or index I/O for that table. |
| New table | Encode its constraint order and checked schema. Use the same typed row and index preparation. | Private descriptor with a fresh TableId. |
| All tables prepared | Finish the name tree, persistent TableId high water and root set in one successor tail. | Candidate owns checked after-images under one root. |
| Publication | Confirm the owner and base anchor. Use the V3 WAL and publish only after acknowledgment. | The complete successor, definite rejection before arm or the existing indeterminate outcome after arm. |

Existing RowIds and table identity counters never change on update or
consolidation. The current directory omits erased RowIds and preserves
the issued high water, including an empty table with erased identities.
Older checkpoints still read their original records and roots. During dirty
table rebuild every emitted record version is the successor generation.
The [singleton append](v3-sql-point-append.md) retains the unaffected
directory, index and row images. The one new record uses the successor
generation and preserves its original canonical encoding.

Unary physical index keys use the declared domain and reference the exact
emitted RowId. Composite key order is carried by the schema and enforced by
the owning SQL catalog on both statement admission and reopen. A composite
index root is reserved for a future typed tuple codec. Row, column and
hybrid retain the exact requested layout, base prefix and logical encounter
order. The V3 physical rows are canonical typed records. Recovery rebuilds
the column segment from the first consolidated rows. Physical column
segments remain a separate refinement with the same SQL layout.

When the base prefix is empty, the table descriptor has the existing
104-byte version 1 body. With a positive prefix in a column or hybrid table,
version 2 appends the unsigned 64-bit little-endian prefix at offset 104.
Version 3 appends the distinct older logical revision at offset 112 for a
checked pure placement successor. Version 1 or 2 represents equal logical
and physical revisions.
A prefix must fit the RowId high water and be no greater than the checked
live row count. The stored count is independent of RowId gaps. The decoder
requires exact lengths and canonical version choice.

For T catalog entries and per changed table C schema bytes, R live rows,
V encoded cell bytes, and P emitted pages, preparation scans the names
in O(T) after metadata admission. It uses O(C + R + V + P) work apart
from sorting unary keys and validation of tree separators. Sorting a
nonmonotone key sequence costs O(R log R) comparisons and compares the
complete admitted scalar keys. A monotone sequence can bypass sorting
if checked in encounter order. Auxiliary storage includes O(R) locators
and primary keys per dirty table, one row scratch, and the O(P) staged
frames across all dirty tables. Before entering row traversal, admission
checks the minimum possible frame count and then validates each exact
destination against the main and WAL limits. Rebuild work extends to
the whole changed table. Writes across unchanged tables share their
old storage.

For an already admitted all-BIGINT NOT NULL schema whose tagged row fits
inline, a packed delta may borrow its integer lanes and emit the same
bytes without boxing. The ordinary codec retains every other shape, including
nullable columns and wide streams. The refinement uses the generic BIGINT
tag and little-endian bit representation, preserves signed values, and uses
the same bounded record-page packing and publication path.
The [row record scratch](v3-row-record-scratch.md) bounds the staged bytes
for one record page and shares its slot order across native and generic records.

A first and sole SQL write that stages an exact unary BIGINT deletion
from a nonconsolidated table of at most 32 columns can record the old
key and stable RowId under the native point-read budget.
Commit rechecks the table dependency before preparing the native
point-erasure plan. The native index must name that exact RowId.
Its successor shares unaffected paths and writes the verified
tombstone and repaired index in the same V3 WAL. A disagreement with
the durable witness reports corruption. A successful subsequent write
discards the single-operation witness and uses the general table path.
A failed statement and reads preserve the private state.

Verify V3 opening under the public API, several mutations in one WAL
commit, disjoint table preservation, allocation and key errors before
arm, deleted and reinserted identities across reopen, and ordered row,
column and hybrid results and base/delta counts. Fault checks must
recover one exact old or successor state and keep retained roots valid.

## Exact frame reservation for an inline packed table

Before emitting records, a single existing table with a short name,
no consolidated base and inline packed BIGINT rows supplies one fixed
record width. The row page greedily fills identical slots. The directory
and optional unary BIGINT index have constant-width entries. The estimate
uses the native index leaf and branch capacities, including the eight-byte
untagged BIGINT key. The capacity of each level determines its page count
by ceiling division.
When an internal group would leave one child, moving one separator to
its sibling keeps the same number of groups. A descriptor, a single
name leaf, an identity root and a root set complete the candidate.

The estimate reads only checked metadata. Before requesting capacity,
admit the expected last frame against the same main and WAL limits.
A failed reservation keeps the ordinary amortized allocation and must
not move a logical or physical error forward. Image construction and
its bounds remain authoritative. Capacity never publishes a page.
This replaces temporary geometric growth of a contiguous frame owner
with one reservation for its final extent. Estimation takes O(log R)
time for R rows and constant scratch. Record and index construction,
wire bytes and publication order are unchanged.
