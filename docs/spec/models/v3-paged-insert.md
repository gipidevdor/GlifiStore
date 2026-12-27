# V3 paged keyless INSERT

- Status **[I]** for the admitted autocommit profile.
- Requirements `GFS-SQL-001`, `GFS-TX-001` and `GFS-FINAL-PAGED-HTAP-001`.
- Decision [ADR 0062](../../adr/0062-v3-paged-insert.md).
- Composition [ordinary INSERT](transaction-append.md),
  [checked catalog](v3-catalog-reader.md), [root ownership](v3-file-root-ownership.md)
  and [private commit staging](v3-private-commit-staging.md).

The logical operator adds the schema-ordered values of each admitted `VALUES`
row in source order. The existing producer governs column resolution,
coercions, NULL constraints, first evaluation error and parameter and work
charges. Duplicates are ordinary rows of a keyless table. Each new identity
follows the descriptor's issued RowId high water. The durable column prefix
and existing row values retain their original identities and locations.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Serialized current V3 epoch | Admit the bound arguments and resolve the keyless target schema. Acquire the checked canonical extent and cumulative row and cell facts for the actual file owner and anchor. | Reuse the current proof, measure it through checked pages, or delegate an unproved shape to ordinary transaction preparation. |
| Evaluate `VALUES` | Bind and coerce each row in the ordinary order. Charge its exact canonical extent. Retain a bounded prefix or append its checked private frame. Preserve the first staging failure and continue the SQL producer with further private transfers disabled. | The ordinary diagnostic or an exact privately prepared append, after the final parameter-count check. |
| Admit successor | Check new RowId issuance, then apply the added value bytes and cells to the cumulative catalog totals from the target table onward. In catalog order, check each cumulative cell count before its corresponding byte extent. | The decisive logical error, a recorded private transfer error, or one eligible append. |
| Build successor | On a compatible singleton right edge, copy the locator ancestor path. Otherwise stream live old locators, then the new records. Rebuild the table descriptor and retain the original schema, consolidated manifest and untouched catalog descriptors. | One private WAL plan for the exact current root. A rebuilt directory can omit old tombstones while keeping its absolute RowId high water. |
| Publish | Prepare the next epoch and install the checked WAL through the existing authority. Update the cached geometry to the exact acknowledged anchor. | The new epoch owns the append. Older epochs still resolve their original roots. A post-arm I/O error is indeterminate. |

The checked catalog walk accounts for the same schema and value widths as
resident validation. Its per-table cumulative facts preserve physically
independent byte and geometry diagnostics. A cached proof belongs to one
database owner and its exact `Anchor` under the commit mutex. An unrelated
publication leaves its anchor stale. The cache owns only bounded accounting
metadata and holds no live row, page, or epoch. Statement rejection leaves
the authority and its prior proof available. Checked transfer errors from
the source or accounting scan are returned immediately. An unavailable
logical proof delegates old-state diagnostics to ordinary recovery.

For `N` incoming rows, `C` columns and `B` incoming typed bytes, private
evaluation performs the ordinary work and `O(NC + B)` encoding work. A
checked transfer retains only its small resident prefix and a constant
number of row frames. On a cold proof, include every checked catalog page
and decoded value reached and the index verification work. With a matching
proof, add `O(T)` bounded geometry for `T` table descriptors. A singleton
append with compatible destinations uses one right-edge path. The directory
rebuild additionally reads the retained locator pages and emits its
successor directory. The private output owns only new records and directory
and catalog images admitted by the existing WAL and file limits.

Exercise sparse, empty and consolidated sources, large TEXT overflow,
parameter and value errors after prior accepted input, competing capacity
errors, exact RowId high water, prior readers and native replay after a
failure. Keyed append and private writes in explicit transactions retain
their ordinary authority until their separate key and rebase proofs.
