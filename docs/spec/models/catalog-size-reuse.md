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
| Start fresh explicit consolidation | Create a working catalog with no extent and enter `Pending`. Transform and join private segments through the existing consolidation path. |
| Request publication | Apply existing database health, generation and conflict guards. After admission set the next generation and enter `Preparing`. This change preserves a recorded extent because the generation occupies an eight-byte field and imposes no catalog traversal guard. |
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
  applicable when committing in memory. Pending consolidation has no such
  witness and uses complete validation before publication.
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
Allocator behavior, out-of-memory schedules and platform measurements outside
the recorded fixtures remain separate obligations.

The private transaction type stores the owner and extent together. Its SQL
entry point adopts the pair after validating a separate candidate. The commit
path passes the extent as a capacity hint for the existing encoder or reuses
successful validation for in-memory publication. The codec counts bytes and
encodes through the same checked traversal. [Transaction code](../../../src/core/database.cpp) ·
[Catalog codec](../../../src/catalog/catalog_codec.cpp) · [Catalog tests](../../../tests/catalog_tests.cpp)
