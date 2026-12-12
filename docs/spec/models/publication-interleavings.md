# Controlled publication and worker lifetime schedules

- Status: bounded witnesses exercised under native ASan/UBSan and TSan
- Evidence: [integrated native campaign](../../../engineering/evidence/native-publication-integration-2026-11-29/README.md)
- Requirements: GFS-CONC-PUB-001, GFS-PARALLEL-001, GFS-MODEL-001
- Authority: [publication implementation](../../../include/glifistore/concurrency/immutable_publication.hpp),
  [executor](../../../src/concurrency/parallel_executor.cpp),
  [engine/concurrency model](engine-concurrency.md)

This supplement defines bounded schedule witnesses before adding tests. It does
not change the publication algorithm, memory orders, executor protocol or public
destruction preconditions. No call may overlap destruction of its publication or
executor owner. Returned owning snapshots may outlive publication destruction.

Use `M=(Q,D,Sigma,->,Q0,Inv,Out)` from the
[operational-model contract](../operational-model-v1.md). All assertions concern
the admitted discrete schedules, rather than every C++ weak-memory execution.

## Acquisition phases and ownership

`Q={unclaimed,claimed,loaded,protected,validated,copied,released,retry}`;
`Q0={unclaimed}`. `D` contains one reader's selected hazard slot, an opaque
candidate node address, writer-owned current/retired nodes, immutable values,
weak lifetime observations and an optional copied `shared_ptr`. The mode is a
single serialized publisher with one staged reader and bounded hazard capacity.

The existing test-only friend exposes these atomic steps without conditional
production definitions or callbacks. A staged acquisition uses exactly the
source's claim/load/protect/validate/copy/release operations; it is not a paused
invocation of the public `snapshot()` function. Public `snapshot()` calls after
the staged phases also check ordinary admission and current generation results.
The source-to-phase correspondence remains a reviewed obligation, not a proof.

| Transition | Guard, effect and expected outcome |
| --- | --- |
| unclaimed -> claimed | Claim one free slot; its pointer is initially null. Capacity exhaustion is checked by a real public snapshot call. |
| claimed -> loaded | Load the current node address without dereferencing it. A later publisher can retire it before protection. |
| loaded -> protected | Publish that opaque address in the hazard slot. A reclaimed candidate must never be dereferenced merely because its address was stored. |
| protected -> validated/retry | Compare with a fresh current-node load. Equality selects that load's node for copying. Disagreement retries in production and releases the staged acquisition in the rejection witness. |
| validated -> copied | Copy through the validating load's pointer while the node remains hazard-protected. A publication may occur between validation and copying. |
| copied -> released | Clear the hazard before releasing its slot. The copied owner independently retains the value while the writer can reclaim its retired node. |

Test witnesses pause at four boundaries:

1. A reader has loaded the candidate but has not stored its hazard. The writer
   publishes once and reclaims the unprotected value. The reader stores only the
   old address, fails validation, performs no dereference, clears the slot and
   then acquires the new generation through the public API. Preparation of the
   replacement occurs while the old node is still allocated, so these two node
   addresses differ without relying on an allocator reuse heuristic.
2. A reader has stored its hazard before validation. The writer publishes; the
   old node remains retired/protected. Validation rejects the old address; after
   release and collection its weak value expires, and ordinary acquisition works.
3. A reader validates before the writer replaces the node, then copies the
   protected owner. The writer publishes again while that hazard is held.
   Releasing the hazard allows node reclamation while the shared owner remains valid.
4. All slots are claimed, including a claimed/null slot and distinct protected
   generations. A public call returns `busy`; releasing slots restores admission.
   Repeated publications preserve the bounded retired-node capacity and selective
   reclamation. Slot reuse is tested; forced allocator-address ABA and every retry
   schedule remain separate obligations.

Control uses atomic handshakes with explicit release/acquire/SC sequencing, no
sleep-based ordering. Scope cleanup releases parked threads before joining on a
test failure. The schedule names do not imply instruction-level scheduling or
native pointer-provenance/weak-memory qualification on admitted Apple targets.

## Worker exception and borrowed-context lifetime

`Q={idle,admitted,entered,parked,throwing,quiescing,returned,reused}`;
`Q0={idle}`. `D` includes a four-worker executor, bounded index-visit counters,
active callback counts, borrowed callable lifetime markers and test gates.

An invoker thread submits one bounded batch. Four callbacks rendezvous, one
throws, and peers stay parked until the test releases them. The exception result
must be observed only with all started callbacks finished. Every visited index is
invoked at most once on failure; cancellation may leave indices unvisited. The
borrowed callable's destructor must observe zero active callbacks and completed
peers. The executor must then execute a successful batch exactly once per index,
with no writes from the previous borrowed context after its call returned.

| Transition | Guard and obligation |
| --- | --- |
| admitted -> entered | Count each callback entry using independent atomic counters. Index bounds are verified before indexing. |
| entered -> parked/throwing | The bounded rendezvous establishes that all admitted participants entered. One callback throws; other participants await explicit release. |
| throwing -> quiescing | Runtime capture/cancellation remains the production executor's responsibility. The test does not assume which remaining indices cancellation suppresses. |
| quiescing -> returned | Every started callback has left and all borrowed-context accesses have ended. A lifetime marker detects premature callable destruction. |
| returned -> reused | A subsequent successful batch visits every new index once and leaves the previous batch counters unchanged. |

The test does not destroy an executor during an active operation, inject thread
startup failures, force internal channel corruption, or prove all cancellation
interleavings. Existing source-defined `busy`, quiescence and external destruction
preconditions remain intact. OS scheduling and successful thread creation are
environment assumptions. CTest timeouts bound waiting, not a database progress
or worst-case latency guarantee.

## Acceptance evidence

Run the publication/parallel suites under native ASan/UBSan and separately TSan,
with the exact source identity and toolchain retained by the integrating campaign.
Inspect stage/control failures separately from an invariant violation; no
unobserved phase may count as an exercised schedule. Review the actual source
correspondence if acquisition or worker acknowledgement order changes. Passing
finite witnesses does not close GFS-HAZ-005, establish MC/DC, independent qualified
verification, formal reclamation correctness or whole-operation lock freedom.
