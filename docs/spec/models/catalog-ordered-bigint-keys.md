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
The reconstruction consumes no encoded fields and emits no bytes. Other
primary key types keep the original membership checks. Tables without a
primary key have no membership visits.

## State, ownership and modes

Modes are encode, count-only and decode. The outer codec retains its
existing validation and field ordering in every mode. A table starts
`Ordered` for a validated BIGINT primary key, otherwise `Membership`.
The internal state contains the schema ordinal, length and optional last
key of a strictly increasing prefix, and the ordinary membership set.
`Replay` is a private transition before visiting a decreasing key.
`Accepted` and `Rejected` are inherited outer codec outcomes.

Encode and count-only borrow stable values from the input catalog.
Decode's primary column contains the keys already decoded for the base
segment, and its private delta owner contains the already completed delta
records. At any key visit, all earlier admitted keys are available in
those owners. The current key itself may still be local to the cell being
decoded. Decode retains the original owning membership set for fallback
and for other types. There is no borrow into mutable decode storage that
outlives the replay. No mode retries on failure or publishes partial state.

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
  cannot preempt it. Replay adds no new checked codec outcome. Its membership set has the same
  owned or borrowed key representation as the original traversal.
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
