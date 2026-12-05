# Catalog validation without a payload buffer

- Prior contract for GFS-ARCH-001, GFS-STORAGE-001 and GFS-MODEL-001
- Authorities are the [catalog codec](frontend-tooling.md#fe-codec-catalog-payload-encoding-and-decoding-i)
  and [catalog bounds](catalog-codec-bounds.md) models.

## States and modes

`M = (Q, D, Σ, →, Q0, Inv, Out)` has `Q = {Admit, Visit, Account, Emit,
Accepted, Rejected}` and `Q0 = {Admit}`. Data state contains a borrowed catalog,
the traversal position, the cumulative cell and byte counts, temporary
primary-key membership for the current table and an optional owning byte vector.
The catalog remains live and stable throughout the synchronous call. There is
one traversal from the catalog header through schema, base and delta cells.

Modes are `Encode` and `CountOnly`, fixed at entry. The encoder builds the
existing owning `GSCAT001` payload. Count-only validation advances the same
checked byte count for every field and has no payload storage. SQL statement
validation and memory-mode commit can use count-only. File-mode commit uses the
encoder for the bytes passed to the existing persistence authority.

| From / event | Guard, action and outcome | Successor |
| --- | --- | --- |
| `Admit` | Check the existing catalog entry guards and begin the canonical traversal. | `Visit` or `Rejected` |
| `Visit` | Evaluate the same name, schema, dimension, cell, value and primary-key guards in their existing order. The current table's index borrows a stable `const Value` for every admitted key. | `Account` or `Rejected` |
| `Account` | Check `width <= maximum - bytes` before incrementing `bytes`. Text fields account for their original count prefix, text limit and character width in the same order. | `Emit` in Encode, `Visit` in CountOnly, or `Rejected` |
| `Emit` | Append the same explicit little-endian field bytes as the canonical encoder. | `Visit` |
| `Visit` at end | On success the encoder transfers the owning payload. Count-only returns success with no payload. | `Accepted` |
| Any checked rejection | Preserve the first applicable checked code and diagnostic from traversal order. Destroy private state, leaving the input and transaction publication untouched. | `Rejected` |

The standard allocation exception path remains separate from checked rejections.
Eliminating temporary allocations can prevent allocation failure that an encode
would encounter. Allocation may still fail when constructing key/schema indexes
or checked diagnostics.

## Invariants and refinement obligations

- In both modes the cumulative byte count is the extent of the successfully
  visited canonical prefix and never exceeds the 320 MiB catalog cap. Encode's
  vector holds exactly those bytes. Count-only's memory excludes any payload
  vector, including copies of TEXT being accounted for.
- A table's temporary key index lives entirely within its traversal. Borrowed
  keys designate existing cells in immutable base columns or live delta rows.
  Value-based hash and equality use the same `std::hash<Value>` and Value
  equality as the owning membership check. Type, nullability, finiteness and
  text bounds are checked before insertion. Key references are destroyed before
  returning to any caller that can destroy or mutate the catalog. The decoder
  continues to own its membership keys while constructing new cells.
- The refinement maps both mode counters to the same canonical prefix. The
  existing payload order, width and generation fields identify every emitted
  byte. Multiplicity of equal keys and first checked failure agree in both
  modes, including first failures after earlier fields have consumed the budget.
- The mode changes transient ownership and memory work. It leaves the existing
  transaction state machine, generation checks, health error mapping, commit
  ordering and persisted format under their original authorities. In-memory
  publication follows validation of the same candidate as before.

Verification compares successfully validated and encoded mixed layouts, checks
full checked diagnostic parity on malformed and duplicate-key candidates, and
exercises the exact byte cap and a large logical count with shared bounded
input storage. The existing golden byte witnesses remain applicable. Native
measurement should compare isolated encode and count-only processes with the
same bounded fixture and report latency separately from process peak RSS.
General allocator failure coverage and formal refinement remain open.

## Fixed-width native BIGINT delta refinement

The canonical traversal reaches this route after the table schema and
row and cell totals have passed admission. The delta uses native
`int64_t` storage, so every column is a non-nullable BIGINT. The stable
delta directory fixes one row width throughout the traversal. When a
primary key is present, count-only validation visits each visible key
in encounter order. If a span exceeds the remaining byte budget, it
accounts for each cell in canonical order to preserve the first error.

| From / event | Guard, action and outcome | Successor |
| --- | --- | --- |
| `Visit`, enter native delta | An empty delta has no cells. Otherwise confirm the first row agrees with the schema width. Every logical row shares that checked directory width. | `Account` or `Rejected` |
| `Account`, count-only native delta without a key | Account for the admitted number of cells times the canonical nine-byte cell width. Return the existing byte-cap error if the total would exceed the cap. | `Visit` or `Rejected` |
| `Emit`, native delta | Visit the logical cells of each owning block in row order, including the occupied tail. Write each tag and integer payload through the canonical cell writer. | `Visit` or `Rejected` |

The admitted cell total bounds the multiplication. Every native cell is
valid independent of its integer bits. For a table without a key, the
original per-cell accounting can encounter only the byte-cap error after
width admission, so aggregation preserves its precedence relative to
later fields.
The emitter visits no spare block cells and keeps byte-cap checks on the
same canonical fields. There is no new owner, allocation or publication.
Refinement witnesses compare byte extents and exact payloads for a
multi-block native delta and use the existing incompatible-schema and
snapshot-cap witnesses.

## Contiguous emission of admitted native cells

The encoder may account for one occupied native span at a time. The
directory borrow stays immutable throughout the call. For a span of
`n` admitted cells, check the exact `9 * n` extent against the
remaining output budget before growing the owning vector. The
previously admitted catalog cell total bounds this multiplication.
The empty or short span can use the existing scalar writer.

| From / event | Guard, action and outcome | Successor |
| --- | --- | --- |
| `Emit`, select native span | Borrow only occupied cells after checking the row width. Check the byte extent before vector growth. | `WriteSpan` or `Rejected` |
| `WriteSpan`, write admitted cells | Grow the private vector by the exact admitted extent. For each cell, write its tag, then explicitly encode the eight unsigned payload bits in little-endian byte order. Increment the write cursor by nine bytes. | `Visit` |
| `WriteSpan`, allocation failure | Unwind the private encoder under the existing allocation contract. Partial output never transfers to persistence or publication. | `Rejected` |

Within the native span all cell bits are valid, so the sole checked
rejection is the original byte cap. Checking that cap at span entry
leaves its code and diagnostic ahead of any later field rejection.
No view of the output is borrowed across growth. The logical size
advances by the same count and admission emits the same tagged bytes
in the same order. No native object representation becomes a wire
field. Existing count-only, mixed-cell and decode traversal remain
the reference guards. Refinement witnesses include signed extrema,
partial block tails, exact wire comparison and the original size
error on a native span that crosses the byte cap.
