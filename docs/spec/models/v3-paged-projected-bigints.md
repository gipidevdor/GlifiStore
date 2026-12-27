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
| Eligible dense BIGINT schema and no indexed point route | Visit the bound projections, WHERE and HAVING syntax once. Add the group keys and direct projected columns. Sort and deduplicate the source ordinals. Aggregate scans also admit a row-only schema through the checked inline decoder. | A checked compact schema and remapped direct ordinals. Empty selection is admissible. |
| Proper subset of the full schema | Prepare the cursor's checked projection, then evaluate the existing operator over its compact row lanes. | The same reached expressions and operator charges. The source checks reached segment identity once per row and opens only the required segment column pages. |
| Linked row locator with a prepared inline projection | Check the exact inline prefix, width and byte budget. Validate all source tags before decoding the admitted ordinals into reusable private signed cells. The Apple ARM64 kernel gathers eight tags from a bounded 64-byte load and reduces exact equality. Its final partial group follows the scalar recurrence. | Only selected payload values are decoded. The entire row still carries its ordinary logical width and byte charge. An empty projection checks every tag. |
| Inline eligibility or validation fails | Discard private cells and use the ordinary complete typed ROW decoder before gathering selected values. | The ordinary checked diagnostic in source order. A malformed omitted cell still reaches the ordinary decoder. |
| Sequential projected scan or aggregate replay with a private destination | Clear the destination's cells without releasing its capacity after the reached row has passed the same admission checks. For segment rows, reuse that capacity while assembling the reached lanes. Expose cells to the synchronous evaluator only after witness, value and extent checks succeed. | One reusable row. The next step can overwrite it. A failure closes the cursor and the caller discards the private contents. |
| Unqualified layout | Use ordinary complete typed ROW decoding. | The original checked reader and diagnostics. |
| Aggregate or window replay | Rewind the same cursor and reuse its prepared projection and remaining read budget. | The source and SQL bindings retain their original lifetime and order. |
| Failure | Discard private output and release the cursor. | The first reached checked error. |

Compared to the full cursor, decoding work for a segment row follows the
number of required columns and reached pages. The original source column
width still governs cursor row, cell and byte budgets. Exactly one
ordered compact schema is prepared per statement. A skipped column's
physical data fault remains deferred until a demand reaches its page.
Indexed hits retain their existing key and row witnesses.

The sequential destination belongs to the scan or replay stack. Callers
borrow its cells for one invocation and retain only owning results or
group keys. The owning cursor entry point uses the same decoder with a
fresh destination. Segment lanes are reached in the same order as the
owning decoder. The storage and SQL budget checks retain their positions
and replays still validate the reached pages. Reusing an allocated
destination removes allocation on subsequent rows of the fixed width.
The first allocation can fail through the existing limit outcome.

For an inline row with source width C and selected width K, every tag must
be inspected and K values must be emitted. The physical page reads remain
the same. The vector route groups eight cells and reads the first 64 bytes
only after admitting all 72 bytes. The indices 0, 9, ..., 63 identify the
same tag bytes that the scalar loop compares. The scalar tail and the
portable route read only admitted tag bytes. The codec uses the existing
little-endian signed decoding for the selected payloads. Runtime is
O(C + K) and the reusable scratch and output use O(K) space within the
checked maximum inline width. A rejected attempt adds at most one
O(C + K) private check to the ordinary decoder and does not change its
payload budget or the first rejected cell.

For N reached rows, fixed projection width K and P reached page requests,
the contiguous segment and inline routes use O(K) retained cells and at
most one capacity allocation per scan or replay. They perform O(NK) output
construction with the same O(P) page requests. The ordinary fallback
retains its complete decode and can move a record allocation of O(C)
cells to the destination. For F fallback rows, their ordinary cell
construction adds O(FC) work and O(C) peak temporary cells. Inline tag
validation and byte and page budgets apply to each reached row, including
empty projections and replay steps that only consult the verified
membership.

Verify unaligned source extents, full groups, scalar tails, malformed tags
at every position, signed boundary payloads, unselected columns, empty
projections, insufficient budget and fallback diagnostics. Compare reused
destinations with owning rows across rewind, mixed segment and inline
sources, and rejection after a successful row. Qualify the
native default against the previous source using paired small and wide
fixtures and both physical layouts.
