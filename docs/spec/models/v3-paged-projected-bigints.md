# Projected BIGINT SQL reads from durable V3 segments

- Status [I] implemented.
- Requirements GFS-SQL-001 and GFS-FINAL-PAGED-HTAP-001.
- Composition [checked V3 source](v3-paged-table-read.md),
  [durable column ownership](v3-durable-column-segments.md) and
  [paged keyed counts](v3-paged-keyed-count.md).
- Coordinate contract [compact cursor projection](v3-paged-column-projection.md).

| State and guard | Action | Result |
| --- | --- | --- |
| Bind an admitted paged statement | Bind and validate against the complete original schema. Resolve point lookup eligibility on the original column ordinals. | Exact ordinary metadata and first binding diagnostic. |
| Eligible dense BIGINT manifest and no indexed point route | Visit the bound projections, WHERE and HAVING syntax once. Add the group keys and direct projected columns. Sort and deduplicate the source ordinals. | A checked compact schema and remapped direct ordinals. Empty selection is admissible. |
| Proper subset of the full schema | Prepare the cursor's checked projection, then evaluate the existing operator over its compact row lanes. | The same reached expressions and operator charges. The source checks reached segment identity once per row and opens only the required segment column pages. |
| Linked row locator or unqualified layout | Use ordinary complete typed ROW decoding. A fallback inside a compact traversal gathers its selected cells in compact-schema order. | Typed values match the same retained epoch. |
| Aggregate or window replay | Rewind the same cursor and reuse its prepared projection and remaining read budget. | The source and SQL bindings retain their original lifetime and order. |
| Failure | Discard private output and release the cursor. | The first reached checked error. |

Compared to the full cursor, decoding work for a segment row follows the
number of required columns and reached pages. The original source column
width still governs cursor row, cell and byte budgets. Exactly one
ordered compact schema is prepared per statement. A skipped column's
physical data fault remains deferred until a demand reaches its page.
Indexed hits retain their existing key and row witnesses.
