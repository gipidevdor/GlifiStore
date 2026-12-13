# Private paged durable SQL transactions

- Status **[I]**
- Requirements `GFS-SQL-001`, `GFS-TX-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0064](../../adr/0064-v3-private-paged-sql.md).
- Composition [checked row cursors](v3-paged-table-read.md),
  [canonical catalog accounting](v3-paged-catalog-accounting.md),
  [table dependencies](concurrent-table-writers.md) and
  [private WAL staging](v3-private-commit-staging.md).

An active durable transaction owns a retained epoch, its bounded table
dependencies, and at most one acknowledged private row owner per changed
table. A private row owner consists of checked frames, stable live RowIds,
logical layout coordinates, and an indexed ordinal directory. Its unlinked
scratch has no authority over the database file. Old values read from the
retained epoch have the same schema and ordering as normal V3 cursor input.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Active, resolve a table | Prefer a complete private owner for the exact name. Otherwise bind the retained base root. Capture the ordinary observed-table dependencies. | One immutable statement input with exact live order. |
| Prepare a statement | Use the ordinary type, NULL, expression, parameter and work rules. Stage at most one candidate for the selected table. Verify key uniqueness and settle row geometry, canonical bytes and cells before installing it. | A complete private successor, or failure with the prior view still usable. |
| Read after a private change | Resolve every named source through the same transaction view, including nested and correlated operands. Techniques tied to the old physical source require their own current witness. | A completed result with ordinary encounter order and ownership. |
| Commit with changes | Serialize the file. Compare the observed identities and revisions with the latest root and check the merged accounting. Allocate the final destination addresses and stage one successor for all changed tables. | A complete private WAL plan or conflict and rollback. |
| Arm and install | Use existing V3 WAL, synchronization and recovery authorities. Transfer the prepared canonical prefixes using the current table identities and the writer's deterministic assignment for newly created names. Release the transaction after the terminal outcome. | One acknowledgement for all changes, with accounting owned by the successor anchor, or an indeterminate outcome for the existing poison contract. |
| Roll back or close | Release the private owners and pinned root. | No database bytes or published state change. |

Each new record is encoded after width, identity and quota admission. RowId
counts are independent of live row ordinals and include independently checked
high-water values. Previously successful statements survive a later rejection.
Before a successful statement replaces its prior owner, the new complete
owner can coexist with that prior owner and the committed base. A durable
commit assigns final TableIds, PageRefs and generations using one authority.

For `R` logical rows and `B` encoded bytes in a changed table, a complete
rebuild reads and writes `O(R+B)` data before key verification. Key comparison
and index preparation have their own bounded page and comparison costs. The
streaming owner retains a fixed frame directory prefix, bounded page windows
and the active row. One currently evaluating statement can own a second
private copy of its changed table. Checked row, cell, byte, observed-table and
WAL limits continue to apply. A known singleton or otherwise admitted fast
path may use shared old locators when its old-to-new witness proves the same
logical result, diagnostic order and durable publication.

Verify typed multi-statement read-your-writes, failed statement preservation,
rollback, old snapshots, mixed layouts, concurrent disjoint rebase, same-table
conflict, limit and overflow diagnostics and exact whole-candidate WAL replay.
