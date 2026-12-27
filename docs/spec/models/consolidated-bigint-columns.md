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

## Page-backed large dense columns

The immutable segment still owns one independently sized contiguous vector
per dense column. A capacity request from 16,384 through 1,048,576 signed
cells admits a private native mapping. Size the mapping to the least
power-of-two cell count covering the request. Start the lifetime of a
typed array for that extent without initializing its words. Dense
column resize without an explicit value starts the lifetime of each
added element without writing it. This operation is confined to private
builders that write all elements before sharing them with readers.
Append, copy and resize with an explicit value initialize their elements
normally. Smaller requests, wider allocator requests outside the
admitted range and rebindings to other object types retain ordinary
allocation. A refused mapping raises the ordinary allocation failure.

| State and guard | Transition and outcome |
| --- | --- |
| Preparing, bounded capacity admitted | Allocate the private array. Retain the requested capacity as determined by the ordinary vector operation. The unused mapping tail holds no accessible cells. |
| Building, serial or independent range writer | Populate the exact elements of the private vector with the existing cell and summary rules. Each native writer receives only its existing disjoint range. A partial decode drops its unwritten suffix before issuing any read view. |
| Live, snapshot borrowed or privately copied | Keep the vector's complete address range live with its column owner. A moved vector transfers the allocation. A copied vector owns its independently initialized cells. |
| Last owner releases the vector | Destroy its elements through the existing trivial destruction contract and unmap the extent implied by the capacity request, or return an ordinary allocation to its original allocator. A pinned catalog retains ownership. |
| Preparation or decode fails | Discard private elements without reading them. The same release rule preserves the original error and publication boundary. |

For `R` rows and `D` large dense columns, the logical resident payload
remains `R D sizeof(BIGINT)`. The unpopulated virtual reserve per admitted
column is bounded by the next power of two, within the absolute extent
cap. Only pages touched through initialized cells contribute resident
payload. Each large column uses one mapping and one release. An append
or vector growth copies only the elements required by the existing
vector contract. The allocator keeps no mutable bookkeeping or inactive
pool, so all private pages become releasable when that vector's last
owner ends. Process RSS still includes allocator metadata, ordinary
columns and other live owners. Native allocator-zone counters do not
measure the mapped cell payload.

Verify exact signed values at the threshold and last initialized cell,
ordinary-to-mapped growth, an independent copy, a moved vector, a pinned
earlier generation and byte-equivalent codec roundtrip. Check private
builder completion after disjoint writes and exact error selection when
discarding an incomplete decode. Measure peak and current RSS with wide
durable consolidation followed by a same-process close and reopen. Keep
a fresh reopen and small column fixture as controls, and distinguish
logically freed allocations from the native resident set.

## Reuse of a dense predecessor

A builder can borrow the complete typed prefix of the pinned predecessor when
its cell span covers the predecessor row extent. When the destination needs
BIGINT bounds, reuse also requires a complete non-null summary from that same
segment. Otherwise the ordinary visitor reads and summarizes each cell.

Each builder copies its own slice of the prefix and visits only the live delta
suffix. The whole-column builder merges the predecessor summary once. For a
split column, the job starting at row zero contributes the predecessor summary.
Other jobs contribute only their delta summaries. The minimum, maximum and
unsigned modular sum produce the same result as folding every signed cell.
The jobs publish their completed slices and summaries at the existing join.
The source remains immutable throughout preparation, including when a reader
pins it beyond installation of the replacement.

For `B` reusable base rows and `T` live delta rows, each dense column still
copies `8(B + T)` bytes of payload. Bounds accumulation visits `T` cells and
merges at most one base summary. Verify signed extrema, suffix boundaries,
range splits crossing the base boundary and pinned readers.

For an eligible packed delta without a predecessor, [packed tiles](packed-consolidation-tiles.md)
reuse each borrowed source block across a group of adjacent destination columns.
Each group owns its column vectors and summaries through acknowledgement.

## Bounds and verification

For `R` rows, `D` dense columns and `G` ordinary columns a new segment owns
`8 R D` bytes of integer payload and `R G` ordinary values, excluding
allocator rounding, metadata and owning TEXT. Preparing it reads and writes
each logical cell once in the same asymptotic time. All outer vectors are
bounded by schema width. Range boundaries and temporary summaries are bounded
by the existing admitted workers. During replacement the scanned generation,
the new base and any older pinned generations may coexist. Eligible
[point updates](consolidated-bigint-point-update.md) detach only assigned
dense arrays and retain the other column owners. File commits
also retain the admitted private [V3 publication plan](v3-sql-catalog-publication.md).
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
