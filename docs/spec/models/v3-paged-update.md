# Fixed-width paged V3 autocommit UPDATE

- Status [I] for the admitted autocommit profile.
- Requirements GFS-SQL-001, GFS-TX-001 and GFS-FINAL-PAGED-HTAP-001.
- Decision [ADR 0060](../../adr/0060-v3-paged-update.md).
- Composition [checked table cursor](v3-paged-table-read.md),
  [paged DELETE publication](v3-paged-delete.md) and
  [private V3 commit staging](v3-private-commit-staging.md).

The admitted row-backed or consolidated table contains only inline BIGINT NOT NULL
columns. It has either no primary key or a unary BIGINT primary key.
The ordinary binder resolves assignments in source order. The paged
variant admits assignments to non-key columns. An exact unary key lookup
eligible for the existing sparse update keeps that path. Every selected row
evaluates all replacements against the old row and installs them together
in a private owning copy. The result count and predicate work use the
ordinary UPDATE contract. Fixed-width changes preserve row count, logical
cell count, canonical bytes and key identities.

### Statement-local UPDATE source ordinals

Number assignments in source order. The shared UPDATE binder initializes
each of its first eight inline slots before binding that assignment. A direct
column source records its exact syntax identity and ordinal in the matching
slot. A computed source leaves the slot empty. Further assignments follow
ordinary binding. The immutable syntax and single target schema outlive every
row visit, including private staging. No slot crosses statements or schemas.

Only replacement evaluation supplies an assignment index. An in-bounds slot
whose syntax matches the exact source may supply its ordinal after the
ordinary expression work debit and row guard. Reject an ordinal outside the
schema as corruption before cell access. Predicates, nested expressions and
any unmatched slot keep ordinary resolution. Reuse the same leaf borrowing,
text charging, coercion and staging so simultaneous replacement, NULL and
first failure are preserved. For A assignments and N matched rows the binder
initializes at most min(A, 8) slots with no extra allocation. Each admitted
source uses one direct slot lookup per row, independent of column count and
name length. Total matching work is O(N A) for the A replacements, plus
ordinary resolution on fallback, expression, text and row ownership costs.
The engine tests exercise reordered schemas, a mixed expression, swaps,
a NULL and the ninth assignment beyond the inline bound.

| State and guard | Action | Result |
| --- | --- | --- |
| Durable autocommit with matching root under writer serialization | Admit bound values, table shape, predicate and all assignment targets and expressions. | Checked paged execution or existing transaction preparation for a different shape. |
| Evaluate live rows in directory order | Decode one row, apply the ordinary work and NULL rules, and stage matching owning replacements. Stage every other row backed by the physical segment in the same order. Record the corresponding staging bits. Record the first scratch failure and continue ordered evaluation with scratch writes disabled. | The first reached input or SQL failure, or a private result after the final parameter-count check. If SQL evaluation completed, propagate a recorded scratch failure before planning pages. |
| Validated target, replay directory | Traverse the same original epoch by RowId. Read staged rows at checked fixed offsets. For a unary key, confirm its exact checked index mapping to the old RowId. Keep original untouched row record locators. | A leaf-sized window contains old record locators and witnesses for newly emitted row pages. |
| Flush each bounded window | Write each staged record. Bind its new qualified coordinates in the same encounter order and copy one leaf of the successor directory. | Private after-images and ordered branch fences. Untouched row records keep their original RowIds, versions and values. |
| Complete private target | Keep the schema, original index, requested storage and RowId high water. Advance the table revision and clear the logical and physical segment prefix. A zero-match UPDATE on a row-backed table reuses the directory. | The ordinary V3 WAL and the paged mutation's prepared publication owner acknowledge the result. |

Each staged row has a known width. The spool's checked typed record
uses the fixed record overhead plus its exact encoded BIGINT cells. Its
ordinal advances once per staged row. Decode confirms width and types
before a page writer can borrow any native lane. A bitmap holds at most
one bit per admitted logical row. The additional replay state stores one
leaf's locators and one record page. Repeated key probes share one fixed
physical page-read allowance. No candidate page reaches main until
complete ordered validation and WAL admission.

For `N` reached rows, `R` rewritten records, `P` pages and `C` columns, work is
the ordinary checked traversal and SQL work, plus a locator rescan and
`O(RC)` encoded cells. Unary index witnesses add at most one bounded
root-to-leaf search per staged row. Private spool I/O is proportional
to the rewritten cells. The durable writer emits one window's touched record
pages and its share of the replacement directory. Fixed buffers,
bitmap, directory fences, and the existing V3 image spill bound its
memory. Unvisited index descendants retain their deferred checks.

Verify SQL and storage errors, original-RHS ordering, a retained old
snapshot, exact untouched record references, stable RowIds and key
mapping, a zero-match revision and exact reopened results. Test qualified
segment demotion on a miss and a match, with a retained old snapshot.
Variable payloads and private explicit writes retain their existing authority.
