# Ordered BIGINT key validation in the catalog codec

- Status [I] implemented after prior review.
- Requirements GFS-ARCH-001, GFS-STORAGE-001 and GFS-MODEL-001.
- Code and checks [catalog codec](../../../src/catalog/catalog_codec.cpp) and
  [catalog tests](../../../tests/catalog_tests.cpp).
- Authorities are the [catalog codec bounds](catalog-codec-bounds.md),
  [count-only validation](catalog-count-validation.md) and
  [fixed-width point layout](fixed-width-v2-point-update.md).

The existing codec validates every primary key in canonical encounter order.
For a table, this is the base primary column in row order followed by the
primary cell of each delta row in row order. Each visit follows that cell's
tag, type and constraint admission. The optimization represents a strictly
increasing signed BIGINT prefix by its size and last key. An integer
decrease reconstructs the existing membership set from the admitted prefix.
The reconstruction consumes no encoded fields and emits no bytes.
The [typed refinement](#ordered-validation-for-other-scalar-keys)
extends ordered admission to the other scalar key families. Tables without
a primary key have no membership visits.

## State, ownership and modes

Modes are encode, count-only and decode. The outer codec retains its
existing validation and field ordering in every mode. The original
BIGINT specialization starts `Ordered` for a validated BIGINT primary key.
The internal state contains the schema ordinal, length and optional last
key of a strictly increasing prefix, and the ordinary membership set.
`Replay` is a private transition before visiting a decreasing key.
`Accepted` and `Rejected` are inherited outer codec outcomes.

Encode and count-only borrow stable values from the input catalog.
Decode's primary column contains the keys already decoded for the base
segment, and its private delta owner contains the already completed delta
records. At any key visit, all earlier admitted keys are available in
those owners. The original implementation of this refinement retained
owning decoder membership for fallback and other types. The
[borrowed decoder refinement](#borrowed-membership-during-decoding-i)
defines the current lifetime and storage contract. No mode retries on failure
or publishes partial state.

| State and event | Guard, action and outcome |
| --- | --- |
| `Ordered`, first or greater key | Use the already checked signed BIGINT value. Advance the prefix and last key. There is no membership allocation. |
| `Ordered`, equal key | The previous key already proves a duplicate. Return the existing corruption code and diagnostic at this visit. |
| `Ordered`, lesser key | Enter `Replay`. Read only the admitted prefix, base first and then completed delta records. Populate the existing membership representation. Check the decreasing key against that representation immediately, before visiting any later cell. Enter `Membership` on success. |
| `Membership`, visit | Perform the original insertion and equality check. A duplicate retains the existing corruption code and diagnostic. |
| Either mode, outer rejection | Preserve the first applicable checked diagnostic of the original traversal. Release private output and membership state. Standard allocation faults keep the enclosing codec contract. |
| Either mode, finish | Publish any eligible fixed-width layout only if the visited primary sequence remained strictly ascending. Leave every existing shape and encoded-offset guard intact. |

## Invariants and refinement

- `Ordered` names a unique signed increasing prefix. Its endpoint
  proves admission of a greater key and rejection of an equal key.
  The optional endpoint admits `INT64_MIN` without sentinel arithmetic.
- `Replay` reads exactly the previously validated key count. The base
  portion is a bounded prefix of the primary column. The remainder comes
  from completed delta rows, bounded by the previously checked row limit.
  For encode, unvisited source values are excluded by the same count.
  Replay can visit the prefix at most once per table.
- `Membership` equals the set of all keys accepted so far. Reconstruction
  therefore preserves the same duplicate decision at the current key.
  Existing errors in subsequent columns, dimensions, lengths and tags
  cannot preempt it. Replay adds no new checked codec outcome. Ownership of
  membership entries follows the mode's current refinement.
- Successful encode bytes, byte counts, decode values and point layout
  geometry are unchanged. The catalog and v2 durability contracts remain
  under the same authority. Memory for ordered BIGINT validation is
  constant. Fallback retains the existing asymptotic memory bound. The
  replay adds one bounded pass over the already admitted prefix and no
  source or destination byte-scan pass.

Use checked test witnesses for ordered base/delta tables, disorder in each
segment, duplicate at the last key, duplicate after replay, signed endpoints
and malformed later cells. Compare exact encode bytes, decoded rows, count-only
extent, fixed-point metadata and the diagnostic precedence on corrupted
payloads. Bounded native reopen measurements compare the original and refined
builds against identical 60,000-row mixed base/delta fixtures. A late-disorder
control swaps only the final two keys and exercises a near-maximum prefix. This model leaves exhaustive
allocator-fault coverage and formal implementation refinement open.

## Borrowed membership during decoding [I]

This refinement keeps the existing grammar, wire bytes, encounter order and
checked outcomes. The membership set stores read-only references to checked
`Value` cells instead of owning copies. All reads and appends take place in the
private decoder on the calling thread. The input span, schema, base column
vectors and delta blocks retain their existing owners. No reference is returned
with the decoded catalog.

The membership relation begins `Empty`, enters `Base` or `Delta` when the
corresponding segment extent is admitted, then enters `Finished` or `Rejected`.
Ordered BIGINT validation keeps its existing ordered, replay and membership
modes. A table with no primary key does not visit the set. Positive base row
count allocates and attaches a private segment. Each base column reserves its
admitted row count before cells are appended to that column. The delta begins
each row with an initialized slot of the admitted width in a private block.

| State and event | Guard, transition and outcome |
| --- | --- |
| `Base`, visit cell | Decode and validate the cell. Move it into its reserved column before checking its key. Check membership immediately at the primary column visit, before reading another cell or changing its bounds. |
| `Delta`, visit cell | Decode and validate the cell. Move it into the current row's fixed slot and check the primary key immediately. A malformed later cell cannot take precedence over a previously rejected key. |
| `Delta`, finish row | End the mutable borrow. Completed cells keep their addresses through subsequent row allocations. |
| `Base` or `Delta`, BIGINT fallback | Replay exactly the admitted prefix into the same borrowed set. The prefix count excludes the current base cell or delta row. |
| Any active state, reject | Destroy the membership set before the candidate table. Read or allocation failures publish no partial state and retain the enclosing codec's checked or exceptional outcome. |
| `Base` or `Delta`, finish table | Destroy the set before moving the validated table to its catalog. Return the existing owning catalog only after all tables and trailing bytes are checked. |

**CAT-KEY-1.** Each borrowed cell is live and immutable until the set is destroyed.
Reserve prevents reallocation of a partially populated base column. Decoding
never clones or exposes the delta directory. A block append can extend the
directory and fill a private tail, while accepted keys stay in their existing
fixed-width slots. This uses the private decoder's exclusive append-only
state and the [delta storage model](delta-row-ownership.md).

**CAT-KEY-2.** The same variant hash and value equality check the same admitted
keys in the same order. Replay consumes only the checked prefix and leaves the
fixed-width point-layout admission unchanged. The set retains one fixed-size
reference key per admitted value and does not copy TEXT payload bytes. Set node
and bucket allocation remain bounded by the existing admitted primary-key count.
There is no new retry, publication or durable transition.

Verify exact decode and re-encode bytes across base and multiple delta blocks,
including empty, embedded-zero and long TEXT keys. Use duplicate base, delta
and cross-segment keys with a malformed later cell to witness old diagnostic
precedence. Compare native process peak RSS and reopen time against the owning
set on the same persistent fixtures. Allocation exhaustion and formal C++
lifetime refinement remain open.

## Ordered validation for other scalar keys

The ordered mode also admits finite DOUBLE, TEXT, BOOLEAN, DATE, decimal,
clock, timestamp and interval keys. The primary column and current cell
have already passed the same type and constraint guards. For each of
these domains, equal comparison identifies the same keys as the
membership set. This includes signed DOUBLE zero and equal DECIMAL
values. The decoder and encoder hold prior borrowed key cells in the
stable owners described above.

| State and event | Guard, transition and outcome |
| --- | --- |
| `Ordered`, first or increasing scalar key | Compare the current cell with the last admitted cell at its existing visit. Keep the current cell address as the endpoint and advance the prefix. This path needs no membership nodes. |
| `Ordered`, equivalent scalar key | Reject at the current visit with the existing duplicate diagnostic. |
| `Ordered`, decreasing scalar key | When at least 64 keys have been admitted, reserve membership for the checked prefix and the current key. Replay the prefix into the borrowed membership set and immediately test the current key. Enter `Membership` and continue under the existing guards. |
| `Ordered` or `Membership`, table complete | Release private state. Only the pre-existing BIGINT layout witnesses are eligible for fixed-width point preparation. |

The encoder, count-only validator and decoder consume the same canonical
cells in the same order. Validation uses constant key scratch for a sorted
typed sequence. The single replay extends the existing bounded
membership cost for a late inversion. Reserving the checked count before
replay avoids bucket growth on that already admitted prefix. The output
format, persistent state and transaction transitions retain their existing
contracts.
Refinement witnesses include mixed base and delta ownership, signed DOUBLE zero,
duplicate detection before later malformed cells and late disordered
prefixes. Native evidence should record an ordered typed fixture and
disorder controls separately.
