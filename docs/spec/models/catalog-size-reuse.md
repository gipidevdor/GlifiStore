# Reuse of validated catalog extent

- Requirements: GFS-ARCH-001, GFS-PERF-RSS-001 and GFS-MODEL-001
- Authorities: [count-only catalog validation](catalog-count-validation.md), [engine ownership and publication](engine-concurrency.md), and [client commit semantics](../client-semantics-v1.md)
- Status: prior contract reviewed before implementation

## State, modes and outcomes

`M = (Q, D, Σ, →, Q0, Inv, Out)` has `Q = {Clean, Editing, Pending,
Validated, Preparing, Terminal}` and `Q0 = {Clean}`. Modes are in-memory and
file-backed. A newly active transaction pins its base snapshot and owns no
working catalog. The data state includes the pinned generation, an optional
private working owner, its optional exact canonical byte extent, transient
statement candidates, and the existing database authority and health state.
The working owner and its extent form one transaction-local value. `Pending`
has a private working owner without a validated extent. `Validated` has one
with an exact extent. During `Editing`, an independent mutable candidate may
exist alongside the previous working value. During `Preparing`, existing
publication and persistence rules operate on the selected working value.

Expected results, storage reconciliation outcomes and exceptional allocation
failures follow the existing catalog, transaction and storage authorities.
Statement validation returns an exact extent on success. The public caller
still receives the statement result, and public commit returns its existing
success or error.

## Guarded transitions

| Event and guard | Action and successor |
| --- | --- |
| Begin a healthy transaction | Pin the current immutable snapshot and enter `Clean`. |
| Execute a read | Read the current snapshot or private working catalog. Keep the working value and extent. |
| Execute a write | Enter `Editing` with a separate candidate. On successful execution and count-only catalog traversal, install the candidate and exact extent together and enter `Validated`. |
| Write parsing, execution or validation fails | Release the separate candidate. Keep the preceding working owner and extent, or the absence of a working value. Return the original failure. |
| Start fresh explicit consolidation | Clone the pinned catalog. A published memory or ordinary file owner can lend its exact extent to the private candidate. Transform and join private segments through the existing consolidation path. Without a source extent, enter `Pending`. |
| Request publication | Apply existing database health, generation and conflict guards. After admission set the next generation and enter `Preparing`. This change preserves a recorded extent because the generation occupies an eight-byte field and imposes no catalog traversal guard. |
| Consolidation rebases on a later published catalog | Keep the existing table dependency checks and merge. Drop the captured extent because the unrelated table changes may change the merged byte count. |
| `Preparing` in file mode | For a recorded extent, request that capacity once before encoding. Then run the full checked encoding traversal. A pending catalog uses the existing growing encoder. Prepare in-memory publication and use the existing file commit sequence. |
| `Preparing` in memory mode | Reuse the already successful catalog validation in `Validated`. Count and validate through the full traversal for `Pending`, then record its extent. Prepare and publish through the existing writer authority. |
| Retryable rejection after entering `Preparing` | Preserve the latest private working value and its extent. The only permitted preceding mutation is the fixed-width generation update. Follow the existing retry behavior. |
| Publication succeeds, conflict rolls back, an indeterminate file commit closes the transaction, or the caller rolls back | Release the working value and extent together. Apply the existing outcome and health transitions. |

The private encoder accepts an optional capacity hint. It applies the existing
catalog byte cap before using the hint and ignores an oversized hint. The hint
does not determine the encoded length, bypass checks or modify the ordering of
checked traversal errors. Allocation may fail exceptionally while reserving a
buffer, just as it may while growing a buffer. No hint is persisted.

## Invariants and refinement obligations

- A recorded extent belongs to the current private working owner. At creation
  it equals the full checked traversal count for that object's exact contents.
  The transaction confines mutation to its calling thread. Read operations do
  not mutate the catalog. A subsequent write works on another owner and can
  replace the pair only after a successful traversal.
- A generation update writes the same number of canonical bytes for every
  possible value. It does not change schema, row contents, limits, constraints
  or key equality. Validation of the unchanged working owner therefore remains
  applicable when committing in memory. Consolidation without a published
  extent still uses complete validation before publication.
- Successful consolidation keeps the schema and every typed cell. Reordering
  the same encoded cells from row-major delta storage to a column-major base
  preserves their total byte length, including variable-length text and NULL.
  Both per-table row counts always occupy the same fixed-width fields. The
  pinned memory or ordinary file extent therefore remains exact throughout
  a successful transform. Catalog dimensions and the per-table logical row
  order remain valid. Worker construction exhausts each selected column and
  joins before replacing the private base. Extent admission takes constant
  work and space. Memory publication of the same captured generation reuses
  it. File publication still uses the full checked encoding traversal.
- A capacity request is bounded by the catalog cap. A correctly sized request
  supplies room for all emitted bytes without further growth. Capacity does not
  enter the writer's canonical byte accounting. Reserved and growing encoders
  retain identical bytes and checked diagnostics under the same traversal.
- No additional mutable authority or persisted metadata is introduced. The
  commit mutex still serializes admission, generation updates, file commit and
  publication. File and snapshot formats, recovery and poison obligations follow
  the existing authorities. The reuse operation introduces no retries or waits.

Verification should compare count extent with the actual canonical bytes for
mixed layouts, check that hints retain encoded bytes and malformed input
diagnostics, and witness cap behavior and failed-statement preservation before
publication, including file reopen. Native Release evidence should compare
matched hinted and growing encodes and report workload and metric scope.
The consolidation regression constrains individual allocations to the exact
payload length for a durable base with a variable-length delta, then checks
the pinned generation, merged rows, payload extent and reopen. The controlled
disjoint-writer fixture covers the rebase path with a changed encoded extent.
The same-generation memory case covers mixed layouts, signed and NULL cells
and an older pinned catalog. No-op consolidation retains the original owner.
Allocator behavior, out-of-memory schedules and platform measurements outside
the recorded fixtures remain separate obligations.

The private transaction type stores the owner and extent together. Its SQL
entry point adopts the pair after validating a separate candidate. The commit
path passes the extent as a capacity hint for the existing encoder or reuses
successful validation for in-memory publication. The codec counts bytes and
encodes through the same checked traversal. [Transaction code](../../../src/core/database.cpp) ·
[Catalog codec](../../../src/catalog/catalog_codec.cpp) · [Catalog tests](../../../tests/catalog_tests.cpp)

## Ordinary file point preparation

This refinement reuses [point planning and block-local installation](memory-point-update-transactions.md)
on the default ordinary file catalog. The published immutable owner can carry
its exact canonical payload extent and, for delta-only ordered BIGINT keys, a
key-order witness. Full ordinary decode and successful ordinary encoding
establish both witnesses on their own row sequence. The key witness is
constant size and adds no key scan or allocation to the codec. The file
authority, persistent format, changed-page discovery and synchronization
sequence retain their existing contracts.

| State and guard | Action and successor |
| --- | --- |
| Clean ordinary owner or validated private owner | Prefer the existing fixed-width persistence plan. Otherwise check the exact extent, key witness, predicate and assignment shapes required by the logical point planner. Opt-in paged, unordered, mixed and unsupported owners proceed through ordinary statement execution. |
| Point plan admitted | Resolve the ordinal or checked miss. Charge logical predicate work in encounter order around all assignment evaluation. Prepare owned non-key values with ordinary type and text bounds and account for their canonical byte difference. |
| Preparation or byte admission rejected | Return the first checked outcome. Keep the prior private owner, witnessed extent, write set and published generation. |
| Prepared | Prepare the write-set entry and copy-on-write path before transferring the owned cells. Preserve row count, key sequence and schema. Retain the adjusted exact extent for ordinary file encoding. |
| Ordinary private mutation or append | Retire the mutated table's lookup unless the append proves strict extension. Fixed persistence staging retains its separate payload-coordinate rules. |
| Commit or rebase | Use the established file commit or rebase. Ordinary encoding checks the entire catalog, refreshes the lookup from its validation and establishes the payload extent for the new generation. Fixed-width commit leaves the extent unchanged. Publish only after successful storage publication. |

Within the guard, every prior catalog dimension is validated. Changed non-key
cells pass ordinary expression and type checks, and the total canonical byte
count is checked before modifying the private row. No additional uniqueness
or schema check can fail. The exact extent belongs to the validated ordinary
catalog representation; it is not inferred from physical file size, padded
pages or an inner schema in a paged catalog. Replacing a key takes the ordinary
path and retires the prior key witness before the private owner is exposed.

Preparation costs key lookup, evaluated expressions and the touched row block
and directory path, plus descriptor copies on first write. Dense BIGINT lookup
is constant time and strict sparse order is logarithmic in rows. Catalog
descriptor copies scale with the table count, and a detached block must copy
its resident values including text bytes. The fast path skips whole-table
evaluation and whole-catalog count validation. A rejected optimization shape
adds bounded binding or witness checks before ordinary execution. Encoding,
page comparison and WAL work at commit remain independently bounded by the
ordinary catalog and storage contracts. The refinement introduces no new I/O
at statement time.

Witnesses exercise growth, contraction, misses, competing errors, pinned
generations, same-table revision conflicts, disjoint commits, private key
replacement and reopen. A paired native observation measures statement
preparation and commit separately on the same variable-width fixture and
verifies all rows after reopen.

## Direct emission with a candidate extent

Status [I] for the indexed emitter refinement.

The ordinary indexed encoder can prepare an output vector with an admitted
candidate extent and fill it by position. The candidate extent comes from the
same optional byte hint used by the growing indexed encoder. It is an output
budget and does not authorize skipping any catalog validation. The generic
catalog and row-record encoders retain their growing storage.

| State and guard | Action and successor |
| --- | --- |
| Known candidate extent of at least 64 KiB and at most the catalog cap | Allocate an owning initialized vector of that extent and start at position zero. |
| Missing, short or over-cap hint | Run the ordinary checked encoder with its existing hint treatment. |
| Field admitted by the existing canonical cap and fits the remaining output | Transfer the field at the current position and advance it by the same byte count as the growing writer. Use explicit little-endian writes and the same canonical cell tags. |
| Field admitted by the canonical cap but exceeds the candidate extent, or valid traversal ends short | Discard the private vector and witnesses, then run one ordinary checked traversal of the original owner. |
| Existing checked schema, byte or primary-key rejection | Return the ordinary checked failure at this visit. Release the private vector. |
| Full traversal reaches the exact candidate end | Transfer the completed vector and install its checked catalog witnesses. |

Output extent and position are separate. A position can advance only after
checking both the logical catalog cap and the physical remaining span. Fixed
width BIGINT tag and payload occupy a single admitted output interval. TEXT
length, payload and checked diagnostics keep the existing encoding contract.
The output never aliases any table values. Only an exact full traversal can
return the prepared owner or refresh derived metadata. Retrying an insufficient
hint starts with no speculative output or attached witnesses. A larger hint
never appends its initialized suffix to the logical payload.

For `B` committed payload bytes and `C` cells, the admitted route initializes
`B` bytes once, emits `B` bytes and performs the existing checked traversal.
It removes byte-wise vector append checks and extra initialization within the
native BIGINT block writer where the same cells are overwritten. Retained
bytes stay `O(B)`. For a mismatch with hint `H`, temporary initialization and
partial emission are bounded by `O(H)` bytes, plus the first traversal's
validation cost and one complete ordinary traversal. The candidate and
ordinary destination allocations do not overlap. Membership validation,
WAL bytes, checksum, root publication and recovery use the current contracts.

Verify canonical bytes with exact, short, larger and undersized admitted
hints, including malformed cells before and after the output boundary.
Compare optimized Release codec duration with the actual prior encoder on
ordered BIGINT/TEXT, native BIGINT and short payloads. The durable SQL control
separately measures statement preparation, commit and exact reopen.
