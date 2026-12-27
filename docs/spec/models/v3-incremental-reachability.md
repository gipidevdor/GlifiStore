# V3 incremental table reachability

- Requirements `GFS-STORAGE-001`, `GFS-TX-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Composition [page reclamation](v3-page-reclamation.md), [file ownership](v3-file-root-ownership.md) and [root retirement](v3-root-set-retirement.md).
- Decision [ADR 0092](../../adr/0092-v3-incremental-reachability.md).

The authoritative operation remains a complete typed content census. Its
logical output is the set of occupied physical IDs and its logical work is the
number of reached checked page references. The lowest absent address sequence,
current root, predecessor, credits, quota and registered reader horizon govern
reclamation exactly as before. Catalog/name edges and each actual table
descriptor are checked in encounter order during every maintenance call.

An exclusively held native file can retain four independently checked table
subgraph witnesses. A witness is created only after the actual descriptor,
schema, segment, row and index walk completes successfully. It binds the
file identity, complete table ID and qualified descriptor, original generation
and extent, exact set of physical IDs reached below the descriptor, and
original logical page-reader invocation count. It contains no persistent
metadata, raw page borrow or externally supplied authority. Physical IDs
are compact 32-bit coordinates because the maintenance cap is 2^26 IDs.
The ordinary graph walker remains authoritative for all unadmitted shapes.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Healthy exclusive owner; fresh catalog walk; actual table descriptor checked | Select exact witness for the same identity, qualified descriptor, table and monotonic extent/generation. Recheck current root and credit exclusions against its IDs. | A reusable checked subgraph or ordinary traversal. |
| Exact admitted witness; original logical reads fit the remaining maintenance budget | Account for every original page-reader call and union its unique address set into the new census. | Same complete occupied set and logical read cap. |
| Missing, stale, oversized, allocation failed, invalidated or insufficient budget | Traverse the ordinary checked subgraph in encounter order. An optional capture records admitted successful reads; discard capture on failure or overflow. | Ordinary reached error or exact subgraph, whether or not a witness can be retained. |
| Complete original subgraph, bounded capture | Sort and deduplicate its physical IDs; install one checked witness, replacing the same table's previous witness or the next bounded slot. | Resident owner only; allocation receipts are not published. |
| Successful durable publication, with ordered reused addresses | Before adopting the target, discard each witness intersecting any physically replaced old address. Identity change or invalid owner ends every witness. | Unaffected table subgraphs remain immutable across disjoint path-copy publications. |
| Poison, close or reopen | No proof can admit a poisoned owner; no witness crosses a native owner lifetime. Raw maintenance and recovery use independent ordinary walks. | Original checked rejection/recovery semantics. |

Let R be logical page-reader calls for one table and U <= R its distinct
physical addresses. Capture is optional for tables whose RowId high-water is
at least 4096 and admits at most 32,768 successful reads for a witness;
allocation failure declines only the optional proof. Retain at most four
fixed 128 KiB address arrays and one additional capture. Sorting costs
O(R log R), with R capped at 32,768. A hit costs O(U + C log(1+U)) for
current allocation exclusions and census union, charges exactly R logical
reads, and eliminates all table-subgraph physical reads and typed decode
work. Rejection adds bounded metadata checks before the ordinary walk.
Publication invalidates proofs in O(4 C log(1+U)) for C reused addresses,
with the existing reuse cap. Catalog traversal, scratch-band selection,
publication I/O and reader horizon remain separately bounded. First graph
failure retains precedence over a deferred census scratch failure. Replaying a
checked immutable witness can eliminate redundant scratch marks and reads;
only actual reached I/O operations can report their native failure.

Verify exact selected addresses and canonical final bytes against the
ordinary path, including cold, warm, changed-table and disjoint table cases;
old-reader and raw pin rejection; qualified descriptor change; reuse of a
cached address; opt-out on logical read cap and capture capacity; allocation
failure and reached malformed content in fresh branches. A witness can
never skip checking a newly reached branch or a different descriptor.
Measure cold census and repeated/disjoint maintenance separately with
matched durability and selected addresses. Persistent retirement ledger,
background reclamation and physical device qualification remain open.
