# V3 SQL point append

- Status [I] implemented as an internal execution strategy of the V3 SQL writer.
- Requirements GFS-SQL-001, GFS-TX-001, GFS-STORAGE-001 and GFS-V3-ROW-OPS-001.
- Composition [checked SQL append](transaction-append.md), [directory append](v3-row-directory-append.md), [primary insertion](v3-primary-index-insert.md) and [catalog row revision](paged-catalog-row-revision.md).
- Decision [ADR 0051](../../adr/0051-v3-sql-point-append.md).
- Evidence [native append and exact recovery results](../../../engineering/evidence/native-v3-algorithm-review-local-2026-12-12/README.md#insert-singolo-con-commit-durevole).

| State and guard | Action and result |
| --- | --- |
| Stage SQL | Use the ordinary checked append and preserve its parameter, constraint and resource diagnostics. A first successful write of one row into an existing nonempty row-only table can retain an eligibility bit. An additional successful write replaces that eligibility. A failed statement leaves the previously staged result intact. |
| Admit at commit | Under the SQL writer authority, check transaction conflicts before planning. Require one written table, a shared schema within the point column cap, typed BIGINT rows, and checked ascending unary BIGINT witnesses on both table owners. Bind the new ordinal to exactly one successor RowId above the old high water. Route unsupported shapes and available tails smaller than the pessimistic page bound through ordinary publication. |
| Bind durable owner | Resolve the former final SQL key through the same bounded point reader as UPDATE. Check its record, RowId, schema binding, descriptor revision, row layout and high water against the old SQL owner. The new key must be strictly greater than that witness. Reject a mismatch before preparing a candidate. |
| Prepare private successor | Place one canonical inline record at fresh tail slot 1. Append its stable RowId to the directory and insert the exact signed key into the primary index. Copy the descriptor and catalog name path with both successor roots and the advanced RowId high water. Complete the private identity and root images. A limit reached while planning either successor tree can fall back to ordinary publication before any effect. |
| Publish | Use the existing commit plan, WAL, durable root switch and immutable SQL publication. A pre-arm rejection discards every private image. The file owner determines any indeterminate result. Earlier SQL snapshots retain the old catalog and row identities. |

The logical result is the ordinary append. The new row appears at the end of
encounter order and the primary index maps its signed key to precisely its
allocated RowId. All existing mappings, live rows and tombstones are
preserved. The physical shape may keep a preexisting tombstone until an
ordinary rebuild. The wire encodings, durability ordering and eager recovery
checks remain V3.

Let `C` be row width, `G` the number of live identity runs, `D`
the directory height, `H` the primary height and `A` the name height.
The witness resolves RowIds in `O(log(G + 1))` time and encodes two
rows in `O(C)` time. The plan reads one path through each tree in addition
to the point witness. Let `Q` count name, schema and witness read requests,
including repeated long-name comparisons. The point witness keeps its
explicit budget. With fixed page size and fanout, planner time is bounded
by `O(C + log(G + 1) + Q + A + (D + H + 1)^2)`. The quadratic term
covers ancestor alias checks and ordered path bookkeeping at the height
cap. Split propagation works within those paths.

The plan reads `O(Q + D + H + A + 1)` pages and writes
`O(D + H + A + 1)` after-images, each through the WAL and main file.
It retains at most that many staged images plus the bounded decoded
schema and name scratch. SQL admission, private delta staging and
disjoint rebasing have their own costs and limits. A local planning limit
adds its bounded work to the ordinary publication cost. Each committed
singleton adds a dedicated row page plus ancestor pages. The append-only
owner retains those pages until a future reclamation mechanism or an
external rebuild.

Verify strict signed order, snapshot visibility, retired RowId preservation,
multiple writes and descending-key fallback, bounded growth, and durable
reopen. The subordinate planners retain tests for node splits, tail limits
and malformed references before publication.
