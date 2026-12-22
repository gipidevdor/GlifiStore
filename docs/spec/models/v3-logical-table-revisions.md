# Distinct V3 logical and placement revisions

- Refinement of GFS-TX-001, GFS-TX-TABLE-001 and GFS-STORAGE-001.
- Composition [table dependencies](concurrent-table-writers.md), [exact-hit row validation](v3-row-version-validation.md), [paged consolidation](v3-paged-consolidation.md) and [private transactions](v3-private-paged-sql.md).

Each checked table descriptor already owns a physical revision that
bounds its reached row versions and identifies physical binding metadata.
Add a logical revision for SQL table dependency validation. Its canonical
implicit form is the physical revision. A pure placement publication
retains the preceding logical revision and advances its physical revision.
Every logical mutation, including a successfully admitted all-miss DML,
advances both revisions. Creation initializes both to its publication
generation.

| Mode and guard | Action | Outcome |
| --- | --- | --- |
| Ordinary descriptor versions 1 or 2 | Decode the existing 104/112-byte body. The implicit logical revision equals the physical revision. | Same durable data and existing conservative dependencies. |
| Layout-separated descriptor version 3 | Decode the 120-byte consolidated body, including a positive logical revision strictly below physical revision. Require a nonzero consolidated prefix and the ordinary checked table/schema/child bindings. | Exact logical and physical identities. Equal versions use the ordinary canonical encoding. |
| Private SQL mutation, including verified miss | Existing logical commit prepares the new descriptor and advances both revisions before arming. | New SQL dependency revision, existing row-version upper bound. |
| Exact pure placement from an admitted consolidation owner | Check actual retained predecessor, schema, stable RowIds, complete row cardinality and unchanged logical values under the current writer. Advance only physical revision; copy the checked earlier logical revision. | Same logical SQL table; fresh physical placement. |
| Raw catalog consolidation request without a private placement witness | After ordinary name and minimum extent admission, stream the current checked catalog, verify each selected predecessor schema, high-water and exact stable RowId/cell sequence, including exact decimal scale and REAL bits. Reuse an existing graph only after that comparison completes. Advance both revisions conservatively. | A mismatching candidate is rejected before output images; unchanged raw content may change placement. |
| Writing transaction observes another table without writing it | Validate table existence, TableId, schema and logical revision. | A purely physical layout change cannot cause a conflict; a logical change or change-and-revert still conflicts. |
| Writing transaction has a general write on a changed physical descriptor | Existing physical-revision validation. | Ordinary conservative conflict under an unsupported rebase. |
| Exact-hit sparse UPDATE source, only physical revision changed | Verify same logical revision, table and schema, row count and high-water plus complete original and latest row identity and values for each edited key. Rebind the private row overlay to the latest physical owner. | Preserve new physical placement and every unaffected row through ordinary sparse or complete publication. |
| Exact-hit sparse UPDATE source, logical revision changed | Existing narrower row-version, immutable index, membership, placement and changed-directory checks. | Changed selected record, metadata-only logical miss or unsupported shape conflicts. |

The full pure placement witness is private to the consolidation staging
owner. It names the exact retained epoch, preceding descriptor and
checked live row count. The writer validates that owner and predecessor
against its latest authority before retaining logical revision. A logical
DML source cannot mint this witness. The retained-row-graph optimization
has its stronger existing separate placement witness; a complete checked
consolidation can retain the logical revision when it changes the physical
graph. Logical revision never bypasses checked schema and page identity,
row version, root or reachability validation. Older descriptors can decode
with conservative revisions. Older decoders reject the additional body
version rather than interpreting it as an ordinary descriptor. There is no
new main-file format version, second catalog or transaction authority.

The raw internal catalog planner has a separate admission proof because its
caller can supply a private table owner directly. It streams the checked
predecessor under the same file access authority and rechecks the anchor.
Its comparison follows table-name, increasing RowId and schema-column order,
including exact NULL alternatives, DECIMAL scale and REAL representation.
The ordinary checked reader verifies the unary key graph; a composite key
uses the same exact preceding row sequence and has no separate index to
reuse. The comparison borrows candidate cells, bounds rows per table and
cumulative cells and encoded bytes by the SQL catalog limits, and uses the
existing checked page-read counter with a finite allowance derived from
the physical high-water and bounded key and overflow traversal. It owns
one current row, its comparison scratch and ordinary bounded reader
scratch, with no second catalog or new staged pages. Work includes a
traversal of reachable metadata and records plus ordinary indexed-key
verification, with O(C + B) added comparison work for C selected cells
and B selected encoded bytes. A malformed persisted predecessor follows
the checked reader's diagnostic; a candidate mismatch rejects before any
publication image. The raw route is independent of the private witnessed
consolidation route and does not change its bounds.

Separating revisions costs one bounded eight-byte field in descriptors
where they differ, no new pages and O(1) metadata work per selected table.
Read-only dependency validation remains O(D log T) checked catalog-name
comparisons for D observations and T tables. The narrow same-table
rebase checks at most 64 original and current indexed rows with the same
source, temporary ownership and I/O bounds as the row-version model.
A full rebuild retains its ordinary time and extent bounds, including
fallback. No additional scan is needed to classify pure layout: the
existing admitted consolidation owner already constructs the exact
logical successor. Reopening retains both revision identities.

Verify old and new exact wire bodies, reserved/version/extent and logical
revision bounds, true logical changes and all-miss revisions, repeated
consolidation, a read dependency followed by a write to another table,
exact-hit same-table layout rebase, conservative unsupported writes and
read/write cycles, stable pinned snapshots, fault and recovery cuts,
and direct reopen of older and changed descriptors. General predicate
and absence validation and general stale write rebase remain open.
