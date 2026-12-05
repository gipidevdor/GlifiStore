# Dense BIGINT columns in a consolidated base

Requirements GFS-HTAP-001, GFS-SCALAR-001, GFS-STORAGE-001 and GFS-PARALLEL-001.
This refines the private representation in the
[consolidation model](catalog-wide-consolidation.md) and its
[range schedule](parallel-consolidation-ranges.md).

## States and guards

| State | Guard and action | Outcome |
| --- | --- | --- |
| Plan | Allocate column metadata after checking row and cell dimensions. Admit signed native cells for a declared NOT NULL BIGINT, including the primary key. | Each ordinal has exactly one selected representation. |
| Transform | Visit the old base, then live delta rows, in logical row order. Write admitted cells directly to a private signed vector. Copy all other cells to their ordinary value columns. | A whole-column job owns one column. Range jobs write disjoint, pre-sized elements. |
| Install | After all jobs finish, check the signed key order directly in the complete key column, or use the existing witness bound to an ordered predecessor. Move the new base to the private candidate. Compare or combine summaries in the existing order. | Publication and conflict checks stay at the existing commit boundary. A pinned old generation retains its original owners. |
| Read | Borrow ordinary cells or expose a dense integer through caller-owned scalar scratch. A checked dense span can serve a typed scan directly. | Identical SQL type, value, order, work charge and result ownership. |
| Encode / decode | Traverse column ordinals and row ordinals in the existing canonical order. Write the existing BIGINT tag and eight little-endian bytes. Accept dense cells only after the same declaration, tag, value and length checks. | Identical canonical bytes and rejection order. A truncated, invalid or exhausted decode publishes no catalog. |

Check a packed primary cell directly from its stable signed slot. The encoder
borrows complete columns and the decoder reserves the admitted native key
column before its first cell. A decoded key is admitted immediately after its
cell reaches a stable slot. Each step retains the same canonical field order.
An encode that can admit the whole column tracks the key sequence before
emitting that fixed-width span. Otherwise interleave key admission and byte
admission at each cell to retain the first checked outcome. An inversion
replays the same admitted prefix across base and delta. The base can retain a
previous boxed primary column and lend the integer in that cell. The delta can
provide its [own signed key borrows](delta-row-ownership.md). Typed validation
combines these stable borrows across both segments. Other key types keep their
ordinary stable cell addresses.

A checked ordered primary bound may use the dense span directly. Generic
callers keep their scratch local to one evaluation or copy the cell before
reuse. No scratch reference outlives its caller. A published segment holds
immutable columns and preserves each BIGINT summary, including its modular
sum and NULL flag. The layouts share one logical catalog and one persistence
format.

## Bounds and verification

For `R` rows, `D` dense columns and `G` ordinary columns a new segment owns
`8 R D` bytes of integer payload and `R G` ordinary values, excluding
allocator rounding, metadata and owning TEXT. Preparing it reads and writes
each logical cell once in the same asymptotic time. All outer vectors are
bounded by schema width. Range boundaries and temporary summaries are bounded
by the existing admitted workers. During replacement the scanned generation,
the new base and any older pinned generations may coexist. For file commits,
snapshot encoding and staging also retain their existing bounded buffers.
One packed key column contributes `8 R` bytes of integer payload. Ordered
admission visits each key once with constant validation scratch, and an
inversion retains the existing bounded membership fallback. Search within
an admitted ordered key span uses the existing checked endpoint arithmetic
or `O(log(1+R))` signed comparisons. No materialized key copy is needed.

Verify signed extrema, mixed retained column types, nullable BIGINT, duplicate
primary keys, concatenation of an old base with new delta rows, multiple worker
schedules, and reopen through the unchanged codec. Compare SQL shapes and
values against the ordinary layout and measure both process RSS and live heap
in a fresh native process. Allocator residency and simultaneous snapshots
can exceed payload sizes.
