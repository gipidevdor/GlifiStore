# V3 BIGINT column page

- Status [P] reviewed wire codec before native verification.
- Requirement GFS-FINAL-PAGED-HTAP-001.
- Decision [ADR 0024](../../adr/0024-final-paged-htap.md).
- Composition [V3 wire](../storage-v3.md) and [BIGINT block](bigint-column-block.md).

A column directory or a private consolidation plan supplies the expected
table ID, schema version, segment ID, zero-based column ordinal, first
segment ordinal, exact active row count and schema nullability. The caller
already holds the immutable checkpoint. This binding authorizes a page of
one column only. The column directory and manifest must prove that exactly
one block owns each live ordinal across the entire segment.

| State and guard | Action and result |
| --- | --- |
| `Preparing`, valid binding, qualified destination and input lanes | Encode one canonical BIGINT block and place it in the V3 column-block page with its binding. The prepared image remains private. |
| `Unchecked`, retained anchor admits requested reference | Validate the V3 envelope, page role, identity and reference. Match the fixed header to the supplied binding before opening the nested payload. |
| `Bound`, canonical nested block, exact row count and nullability | Return a checked view of the existing BIGINT block codec borrowing the immutable page. |
| `Preparing` or `Unchecked`, first failing guard | Return the reported rejection. The failed operation exposes neither an image nor a view. |

The binding has nonzero table, schema and segment identities, a column
ordinal below 10,000 and between one and 256 active rows. The first
ordinal is divisible by 256. Its last active ordinal fits in 64 bits.
A short final block retains its actual row count, with unused bits
governed by the nested codec. Page identity and exact binding are essential
even if two columns contain identical values. NULL occupies an absent lane
in the nested codec and is accepted only when the bound schema admits it.
Values retain the exact signed order and the range selector of the
ordinary BIGINT block.

The fixed 40-byte header has unsigned little-endian fields. Table ID,
schema version, segment ID and first ordinal are 64 bits at offsets 0,
8, 16 and 24. The 32-bit column ordinal is at offset 32, the 16-bit
active count is at offset 36 and the 16-bit codec tag is at offset 38.
Tag 1 names the existing GCB1 encoding. The payload after the header is
exactly that block. The ordinary V3 envelope supplies the checksum and
zero padding. No native object bytes are persisted.

Header checks take constant time and space. Encoding and opening read
at most the fixed page plus the admitted nested block bytes and take
one pass per check in the ordinary block. The view and exact reads need
constant auxiliary space. Its owner supplies the eventual I/O request
and retains the frame until the last view or operation finishes.

Verify signed and NULL scalar equivalence, exact endpoints, the final
short block, independent same-identity page coordinates, malformed header
and nested payload, and rejection before nested decode when the page
binding differs. Segment construction, catalog publication, SQL planning
and native end-to-end effects have separate acceptance witnesses.
