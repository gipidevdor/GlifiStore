# Chapter 5. Concurrency, native execution and experimental verification {#book_verification}

@ref book_storage "← Chapter 4" · @ref book_contents "Book contents" · @ref book_tooling "Chapter 6 →"

@tableofcontents

GlifiStore executes SQL within the calling process. Its concurrency model
coordinates transaction visibility, exclusive authority over file mutations,
and independent computational work. Native macOS interfaces and instruction
selection are encapsulated within the C++23 platform boundary. The following
analysis relates the resulting safety properties to controlled execution
schedules, structural verification and retained native measurements.

## 5.1 Observe a transaction history {#book_verification_histories}

### Visibility, private writes and conflict detection

Let `C(g)` denote the immutable committed catalog at generation `g`. In memory
mode, a transaction acquires an owning pointer to `C(g)`. In file mode, it
acquires the corresponding checked root epoch. A transaction `T` owns that pin,
its private SQL changes, the set `O(T)` of observed table names, and the set
`W(T)` of written table names. Each transaction is thread-confined. Its
observations include the table dependencies of nested queries and unsuccessful
lookups admitted before a subsequent statement error. A write statement stages
its result privately, so its effects become visible to other transactions only
upon successful commit.

For the conservative table guard, write `rev(C, t)` for the existence
and applicable revision of table name `t` in catalog
`C`, with a distinct marker for absence. A stale writer starting at
`C(g)` can commit against a current `C(h)` only if the following condition
holds for its observed dependencies.

```
for every t in O(T): rev(C(g), t) = rev(C(h), t)
```

The guard also covers the transaction's admitted write dependencies. Under
serialized writer ownership, a successful stale writer replaces the written
tables with its validated private versions and retains the remaining current
tables. Generation and revision advancement follow the checked catalog
contract. A failed dependency check returns `conflict`, discards the private
transaction and preserves the current catalog. A read-only commit simply
releases its original snapshot.

Consider two tables, `accounts` and `audit`, at generation 7. Transactions
A and B begin at this generation. A updates `accounts`, and B observes
and inserts exclusively into `audit`. Reader R also pins generation 7.

| Event | Published generation | What can be seen |
| --- | --- | --- |
| A and B stage their writes | 7 | R reads the original tables. Each writer sees its own accepted private work. |
| A commits | 8 | New reads see A's update. B and R still own generation 7. |
| B commits, `audit` revision still equal | 9 | New reads see both changes, R retains both original tables. |
| R closes | 9 | Its former snapshot can be reclaimed when all remaining owners release it. |

If B had also queried `accounts`, A's revision advancement would invalidate
the guard. Even if A subsequently restored a changed value, the revision
would attest to the intervening mutation. Thus two transactions modifying
distinct rows of the same table can still conflict. Table names and revisions
provide conservative conflict detection at table granularity. The concurrent
writer tests exercise a cross-table read/write cycle and the consequent
rejection of a stale writer.

Eligible file-backed BIGINT primary-key UPDATE and DELETE histories can
refine that guard to at most 64 observed table and key pairs. Each selected
row must retain its stable identity, version and value. An enumerated
absence must still be absent. The writer also checks the schema, placement
and statement work allowance under the latest root. Successful rebinding
preserves independent edits. A SELECT, failed observation or unsupported
mutation retains the conservative table guard.
[Row versions](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-row-version-validation.md) ·
[Bounded predicates](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-predicate-validation.md) ·
[Bounded erasure](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-erasure-rebase.md).

Pure placement can advance a table's physical revision while preserving
its logical SQL revision. A dependency on the logical contents can
therefore survive that placement. Exact-hit row replacements additionally
bind the current row locations and versions before planning any writes.
[Logical revision model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-logical-table-revisions.md).

The same example establishes a commutativity condition for the logical merge.
If the two write sets are disjoint and each operation preserves every table
observed by the other, composing the independent table replacements in either
order yields identical logical table contents. The authority serializes their
actual publication. Generation numbers and the resolution of concurrent
conflicts therefore depend on the execution schedule. Dependency validation
visits at most 256 distinct table names, with costs determined by the name
comparisons and catalog lookups. Storage preparation for the replacements is
a separate cost.

By default, `enable_automatic_group_commit` admits a bounded queue when
prospective file writers overlap. The optional `enable_group_commit`
profile uses a fixed collection policy for eligible calls.
Consider two exact-hit transactions that
modify different existing immutable-key BIGINT rows in `accounts`.
They can both prepare at generation 7, and, if the current owner and
both dependency witnesses admit their disjoint union, become visible
together at generation 8. A reader retaining generation 7 can still
read the original balances. The queue order defines a serial history
for the overlapping writers, with one durable publication common to
both. One generation can thus represent multiple acknowledged commits.
Each group has at most eight participants and 64 disjoint observed
table and key pairs, including absences. The
admission lock protects at most eight waiting and eight captured
requests, and is released before acquiring ordinary writer authority.
The leader may collect requests for up to 200 µs. Every caller retains
its private context and receives its outcome before the borrowed
request retires. Conflicting keys and incompatible shapes delegate to
individual commit validation in captured order. A common armed I/O
failure yields indeterminate outcomes for the admitted union. This
bounded group profile preserves the single catalog and publication point.
[Automatic admission](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-automatic-group-admission.md) ·
[Group commit model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-bounded-group-commit.md).

Sources and obligations are in [the client contract](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/client-semantics-v1.md),
[the concurrent-writer model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/concurrent-table-writers.md),
[`database.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/src/core/database.cpp) and
[`concurrent_writer_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/concurrent_writer_tests.cpp).

### Acquire an immutable publication safely

The publication node owns a `shared_ptr<const T>` to its payload. The publisher
prepares a move-only node before persistence, exchanges the current node
pointer after success and retains retired nodes protected by hazard pointers.
Concurrent reclamation makes the acquisition of a shared owner a delicate
operation. The `glifistore::concurrency::ImmutablePublication` class implements
the following protocol.

1. Claim a hazard slot by an atomic compare-exchange.
2. Load candidate pointer `p` from the published atomic.
3. Store `p` in the claimed hazard slot.
4. Load the published pointer again, obtaining `q`. If `p != q`, retry. If both
   are null, report `closed`.
5. On non-null equality, copy the immutable owner through `q`, then clear and
   release the hazard slot.

All metadata loads, stores and exchanges in this protocol are sequentially
consistent. Consider a successful validating load at position `v` in that
order. If the publisher subsequently removes node `q`, the reclamation scan
occurs after `v`, hence after the reader has stored the hazard pointer. The
address remains protected until the shared-owner copy is complete. If an
initial candidate was retired and its address reused before validation, `q`
denotes the allocation observed by the validating load. Dereferencing is
permitted only after non-null equality. The acquired strong owner subsequently
extends the lifetime of the payload independently of the publication node.

With the defaults of `H = 128` hazard slots and `A = 16` validation attempts,
exhaustion of either allowance yields `busy`. Scanning the hazard slots and
performing at most `A` validations costs `O(H + A)` metadata operations and
constant auxiliary space. Let `r` denote the number of retired nodes and `h`
the number of observed hazards. Reclamation scans the `H` slots and can test
membership by linear search, giving `O(H + rh)` work. When both the observed
and retired sets contain at least 64 addresses, it sorts the observed
addresses and performs binary searches in `O(H + h log h + r log h)` time.
Destruction of retired payloads adds its own cost, which depends on their size.

The hazard bound also establishes a bound on retirement storage. After
collection, the `H` observed slots can protect at most `H` distinct nodes.
The next exchange retires at most one additional node, so induction yields a
maximum of `H + 1 = 129` entries before collection. Acquired payload owners
are independent of this bound. A transaction releases its hazard slot after
acquisition and may subsequently retain a distinct catalog or epoch.
Publication exchanges an already allocated node, and reclamation can invoke
payload destructors. Database open checks the native lock-free capability of
the publication and health atomics. The lifetime argument assumes serialized
publishers, immutable payloads and quiescence at destruction. Shared ownership,
SQL execution, allocation and scheduling have independent progress contracts.

The code and controlled tests are in
[`immutable_publication.hpp`](https://github.com/gipidevdor/GlifiStore/blob/main/include/glifistore/concurrency/immutable_publication.hpp)
and [`publication_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/publication_tests.cpp).
The test cases include retirement during validation, slot exhaustion and
use of an acquired owner after its publisher has been destroyed.

## 5.2 Read immutable pages during a durable commit {#book_verification_file_gate}

### Locking and retained roots

A durable database contains a writer mutex, a shared/exclusive file gate
(`commit_mutex`), and a fixed set of SELECT lanes. Let `P` denote the configured
participant bound. A file SELECT probes at most `P` lane mutexes and waits on
the first lane if all probes fail. It then acquires shared access through the
file gate and revalidates the file's health and the admission of its exact
epoch. Each lane owns its reusable checked bindings and query proofs. A writer
acquires the writer mutex before obtaining exclusive access through the gate.
The first lane's writer-related binding state is accessible to the writer
only under exclusive access. Readers release the shared gate after completing
query preparation, then release their lane. Each admitted read uses a single
lane and a shared gate acquisition.

These acquisition rules permit at most `P` concurrent file SELECTs. If each
query requires at most `S` private bytes and `R` file requests, the corresponding
aggregate resource demands of admitted queries are bounded by `P S` private
bytes and `P R` requests, subject to their individual limits. A retained
per-lane cache of checked extent `K` adds `O(P K)` storage. Waiting callers
have independent owners, and long-lived pinned epochs influence reclamation.
The lane bound controls active readers independently of scheduler fairness
and the total number of callers awaiting admission.

### Nonintersection of admitted transport and readable content

A durable writer prepares validated after-images and a successor epoch, then
arms and transfers the WAL, installs the main-file images and anchors, and
retires the WAL. Under a specific transport admission guard, readers can
continue during this physical work. The writer retains authority over the
mutation and ownership of the prepared candidate throughout the interval.
Readers continue to use their previously published roots while the writer
installs the target images.

Let `H(g)` be the base generation's checked high-water page coordinate, and
`R(e)` the set of content-page coordinates that a retained epoch `e` can
read. For the fresh-tail route, every retained readable epoch has high water
at most `H(g)`. Every freshly allocated content page has a coordinate strictly
above `H(g)`. Let `F` be this set of freshly written pages. It follows that

```
R(e) ⊆ {id | id ≤ H(g)}
F    ⊆ {id | id > H(g)}
R(e) ∩ F = ∅
```

The fixed, mutable anchor slots lie outside the SQL content traversal. Readers
use retained RootSets and validated references. WAL traffic uses a separate
stable descriptor. Positional main-file I/O and cursor-private scratch avoid
interference through shared seek positions or buffers. The prepared successor
remains private throughout the transfer.

The exact checked predecessor RootSet constitutes a further admitted reuse
case. A retirement proof establishes its identity and incarnation, the absence
of raw pins, and the absence of live epochs at or below its birth generation.
A temporary immutable claim over the retired address preserves the original
envelope diagnostic if a malformed traversal reaches that address during
transfer. The typed content of admitted readable epochs cannot reach the
predecessor. If this optional check fails, or if the plan includes other reused
or reclaimed coordinates or consumes Reserve credits, the writer retains
exclusive gate ownership throughout transport.

Before adopting the successor anchor, registering and publishing its epoch,
or settling terminal poison, the writer reacquires exclusive access through
the gate. Writer ownership lasts until settlement completes. The safety
argument thus combines page disjointness with an independent invariant over
publication order. A result returned by an old-root reader during transport
remains a valid observation of that pinned view. On an armed error, the writer
settles poison before returning. Subsequent reads that observe poison return
`indeterminate`, including those with an older retained epoch.

@image html book-verification-concurrency.svg "Figure 5.1. One admitted durable-transport schedule. Exclusive preparation and publication surround an interval of compatible old-root reads."

[Open Figure 5.1 at full size](book-verification-concurrency.svg)

For `F_count` transported frames of `B` bytes each, the overlap strategy
preserves `O(F_count B)` transfer work and the synchronization boundaries
of the underlying mode. The ordinary alternating-anchor path has three
armed full synchronization requests, compared with four in the mirrored
protocol. The optional prepared COW intent requires the same three
requests, with the full images written only to a checked fresh main-file
tail. The optional group profile amortizes the synchronization boundary
across the admitted members of one durable publication. In both profiles,
the nonintersection and publication guards remain authoritative. See
[ADR 0075](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0075-v3-alternating-durable-anchors.md),
[ADR 0087](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0087-v3-cow-intent.md) and
[ADR 0089](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0089-v3-bounded-group-commit.md).
The additional synchronization cost is constant, comprising at most one gate
release and reacquisition, with an optional checked read of the predecessor's
page envelope. Page-reuse authorization, SQL visibility and durability
boundaries are preserved. Reader waiting times during exclusive preparation
and final publication remain dependent on scheduling.

Follow the [concurrent SELECT model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-concurrent-select.md),
[durable read-overlap model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-durable-read-overlap.md),
[ADR 0066](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0066-v3-durable-read-overlap.md),
[`state.hpp`](https://github.com/gipidevdor/GlifiStore/blob/main/src/core/state.hpp) and
[`file.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/src/storage/paged/file.cpp).
The deterministic `durable_read_overlap` fixture in
[`concurrent_writer_fault_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/concurrent_writer_fault_tests.cpp)
pauses the writer at transport boundaries and checks reads, poison and
recovery. The file format and recovery contract are covered in @ref book_storage.

Transaction-private mutation preparation uses the same bounded lane admission
as SELECT. The shared file gate protects its immutable base epoch and a
dedicated cache mutex serializes only checkpoint admission. Distinct private
owners can prepare concurrently; final physical planning and publication
remain serialized. The overlap fixture pauses a private spool write and
checks a second writer's private view, ordinary readers and rollback before
the first writer resumes. See the [private preparation model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-concurrent-private-preparation.md).

Cold checkpoint admission still verifies the complete reached catalog and
the corresponding primary-key closure. The admitted unary BIGINT census
shares checked path frames only within one immutable table owner. Every
row pays its original logical index lookup charge and checks its exact
RowId and key. A complete monotone index walk can establish closure through
all checked leaf slots. A decline restores the independent ordinary closure
walk. The new path reduces work while holding the existing cache mutex and
preserves the checkpoint, publication and file-gate authority. General
persisted incremental catalog authentication remains open.
[Checked catalog census](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-catalog-census-reuse.md).

During explicit reclamation the exclusive native file owner can retain
four bounded, checked table-subgraph witnesses. Newly reached catalog and
descriptor edges are still verified, as are the current credit exclusions,
logical read budget and reader horizon. Any published overwrite of a cached
physical address invalidates the corresponding witness before the successor
is adopted. The witness ends with the native file owner. Recovery and raw
maintenance retain the ordinary independent graph walk.
[Incremental reachability model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-incremental-reachability.md).

The [finite protocol model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-finite-protocol-verification.md)
explores a bounded independent abstraction of commit, crash, reader and
Reserve transitions. [SQL metamorphic checks](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/sql-metamorphic-verification.md)
check three-valued predicate partitioning and truth counts across storage
phases. These bounded witnesses complement the native fault and exact-result
oracles.

## 5.3 Bounded parallelism within one operation {#book_verification_parallel}

### Admission, execution and lifetime

Parallel execution of a logical operator requires stable input, independent
output ownership and a sufficiently large workload. Given the advisory native
hardware concurrency `N`, a `DatabaseOptions::max_workers` value of zero
resolves to `max(1, min(N, 8))`. Explicit values from 1 through 16 are accepted,
with one selecting serial execution. The bound includes the submitting
caller. Each database creates a single CPU executor on demand. Independent
file read lanes use the same numeric bound through their own admission
mechanism.

`ParallelExecutor` admits at most one synchronous batch at a time, with up
to 1,000,000 task indices per batch. A nonempty batch of `n` indices uses at
most `min(n, P)` participants. The borrowed callable remains live until
completion, supports concurrent const invocation and returns `void`. Captured
mutable state requires disjoint ownership or appropriate synchronization.
A single-item or single-participant batch executes directly on the caller.
A busy flag rejects concurrent admission before any callback in the second
batch begins, permitting an eligible operator to use its ordinary path.

The executor reserves ranges using atomic `fetch_add` operations of width
`w`. Small batches use `w = 1`, and grouped claims contain at most 32 indices.
The sequence of claimed starting positions is `0, w, 2w, ...`. Each valid
starting position defines a half-open range `[kw, min((k+1)w, n))`. These
ranges are pairwise disjoint, and their union is `[0, n)`. Exhausted claims
invoke no callback. Consequently, every valid index is invoked exactly once
in a successful batch, irrespective of its assigned worker. The checked item,
width and participant bounds also ensure that the final exhausted claims fit
within the cursor's representable range.

@image html book-verification-parallel.svg "Figure 5.2. Illustrative batch with ten indices and three participants. Claim assignment varies with scheduling, and acknowledged completion precedes ordered consumption."

[Open Figure 5.2 at full size](book-verification-parallel.svg)

The worker protocol posts batch pointers before storing the readiness flag
with release ordering. A worker acquires readiness and uses its batch borrow,
then stores completion with release ordering after its final access. The
caller observes completion with acquire ordering. These happens-before
relations establish the visibility of both the borrowed batch and its
completed disjoint outputs. Once the relevant worker acknowledgments have
arrived, the pool can reuse its slots and the caller can release the batch
storage. Completion notifications refer to state owned by the pool.

A callback exception requests cancellation. Callbacks already executing
complete, and participants that have yet to observe cancellation may still
start a callback. The caller waits for every accepted worker before mapping
`std::bad_alloc` to `limit` or another exception to `execution`. The captured
exception can depend on the schedule. Each SQL operator remains responsible
for its prescribed logical error order and consumes or replays prepared
outputs after completion in accordance with its contract.

The executor uses a fixed set of worker slots and borrows the callable. With
`n` indices, `P` participants and unit-cost callbacks, claiming and invoking
indices requires `O(n + P)` work, with `O(P)` worker-control storage. Caller-owned
results and task scratch carry independent costs. For nonuniform tasks, the
useful work is the sum of callback costs. Elapsed time also depends on native
thread parking, wake-up latency and completion scheduling.

### From independent work to SQL-equivalent results

Each default option specifies a supported operator shape, a minimum workload
and the necessary participant availability. The operator models preserve
serial execution for small inputs and explicit serial comparison controls.

| Work | Initial default admission condition | Completion obligation |
| --- | --- | --- |
| Eligible resident predicate scans, exact count and supported signed reductions | At least 32,768 inspected rows, supported shapes and available workers | Join masks or private summaries, settle ordered logical work and diagnostics on the caller. |
| Eligible direct result projection | At least 65,536 selected result cells | Disjoint output ranges, final result in admitted encounter order. |
| Tall-column consolidation by row ranges | At least 32,768 total rows, plus grain and spare-participant guards | Populate independent ranges of privately prepared columns, then install through one commit authority. |
| Bulk write preparation | Configured row or key-cell threshold and operator guards | Check all prepared rows and publish only through the caller. |
| Optional full SELECT materialization | Explicit opt-in, base row and cell thresholds of 256 and 4,096 by default | Retain base/delta order, then evaluate SQL using completed inputs. |
| Optional catalog-wide consolidation scheduling | Explicit opt-in, eligible table columns | Join every accepted output before installing one catalog change. |

The [default admission model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/default-parallel-admission.md)
specifies exact eligibility with the [engine concurrency model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/engine-concurrency.md).
Setting `max_workers = 1` provides an explicit serial control. The bound
applies to participants in an admitted batch. CPU and thread use across the
process depends on the other callers and database instances. Production
file-backed SELECTs use independent checked read lanes and their own cursors.

A numerical reduction illustrates the significance of failure order. The
mathematical sum of `[INT64_MAX, 1, -1]` equals `INT64_MAX`. The checked,
ordered BIGINT fold nevertheless fails at the second element, a failure that
grouping the last two terms would conceal. Parallel evaluation of an eligible
direct BIGINT SUM therefore collects a modular subtotal, the number `m` of
present values, and the bitwise OR `b` of their unsigned absolute magnitudes
for each ordered range. NULL contributes no numeric term, and zero counts as
a present value. If `m = 0`, the range has no numeric terms. For `m > 0`, the
magnitude of every term is bounded by `b`. The triangle inequality gives the
following bound for every local prefix of length `k ≤ m`.

```
|x₁ + ... + xₖ| ≤ |x₁| + ... + |xₖ| ≤ k b ≤ m b.
```

The product `M = m b` is admitted only if `b ≤ INT64_MAX / m`. For an incoming
signed total `s`, the guard `INT64_MIN + M ≤ s ≤ INT64_MAX - M` is sufficient
for every concatenated prefix to remain within the representable signed
range. The unsigned modular subtotal, interpreted using these bounds and the
incoming total, then determines the exact checked signed result. The caller
checks the ranges in their original order. If any range fails the proof,
the caller discards the speculative summaries after acknowledgment and resumes
the original ordered fold with the member budget intact. The bound is
sufficient for safe evaluation and may decline valid sums, including some
ranges containing `INT64_MIN`.

For example, an incoming total `s = 10` and a range `[-3, 5, 0]` yield
`m = 3`, `b = 3 OR 5 OR 0 = 7` and `M = 21`. Every concatenated prefix is
therefore in `[-11, 31]`. The exact terminal sum is `12`, which the subsequent
range can use as its incoming total. The prefix proof preserves internal
overflow behavior and the numeric result. A separate condition governs SQL
work-budget admission. With `R` members and `Q ≤ 64` tasks in the SUM model,
useful work is `O(R + Q)` plus row-resolution work, and auxiliary storage is
`O(Q)`. Failed speculation can add one ordered traversal. The resident
strategy requires zero additional persistent storage or file I/O. Approximate
arithmetic retains its ordered evaluation contract.

The [BIGINT SUM model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/parallel-bigint-sum.md),
[`parallel_executor.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/src/concurrency/parallel_executor.cpp),
[`parallel_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/parallel_tests.cpp)
and [`engine_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/engine_tests.cpp)
connect these arguments to the implementation and regression oracles.

### Queue ownership and progress at a primitive boundary

The public `SpscQueue<T, C>` is a fixed-capacity FIFO with one producer and
one consumer. Its inline optional slots form a circular array of length
`C + 1`. If `p` is the producer position and `c` the consumer position, the
logical occupancy is `(p - c) mod (C + 1)` in `0..C`. Empty means `p == c`,
full means `next(p) == c`. For example, with capacity 3, positions 3 and 0
encode occupancy 3. The next producer position wraps to 0 and a push fails
without moving its argument. Only the consumer can release its oldest slot.

Each enqueue constructs a payload before publishing the new producer cursor
with release ordering. The consumer acquires that cursor, extracts the oldest
payload, destroys the consumed slot and stores its consumer cursor with
release ordering. The producer acquires the consumer cursor before reusing
a freed slot. The two directions establish happens-before relations during
the transfer of payload ownership. Valid payload types support nonthrowing
move construction and destruction. Both per-call metadata work and auxiliary
space are `O(1)`, and total inline storage is `O(C)`. Queue retries and payload
operations belong to the caller's progress contract. Lock-free capability
methods describe the index atomics. This FIFO exposes a separate ownership
primitive. SQL worker execution uses its synchronous batch admission and
worker-slot protocol described earlier.

See [`spsc_queue.hpp`](https://github.com/gipidevdor/GlifiStore/blob/main/include/glifistore/concurrency/spsc_queue.hpp),
[`concurrency_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/concurrency_tests.cpp)
and @ref api_concurrency.

## 5.4 Native platform and instruction choices {#book_verification_platform}

The implementation isolates platform dependencies under `src/platform/`.
Build configuration admits native macOS and checks agreement with the compiler
target. One Darwin backend owns native file resources and supplies checked
positional I/O, synchronization and locking. The engine's C++23 code defines
SQL semantics, transaction publication, the catalog and binary codecs.
Operating-system admission and instruction-feature admission are independent
conditions.

| Native facility | Architectural role | Semantic witness |
| --- | --- | --- |
| Darwin VFS and file boundary | Owned descriptors, regular-file admission, checked positional transfers, file `F_FULLFSYNC`, separate directory `fsync` | Existing error and partial-transfer outcomes, explicit little-endian wire order and durable barriers. |
| ARM64 CRC and polynomial multiply | Compute page/frame checksum on admitted native compile targets | Equal raw Castagnoli recurrence and final complement on any admitted byte span, including zero substitutions and tails. |
| ARM64 typed kernels | Checked signed narrowing/widening, packed comparisons, and native token/byte scans under their feature guards | Exact signed values, token boundaries, checked lengths, padding and original first reached error. |
| Dispatch | Private scheduling experiment with synchronous bounded batches | Exact integer outputs and completion, separately measured setup and caller participation. |
| Metal | Opt-in private filter, count and ordering experiments | Exact CPU oracles, validated output extents and command success before copy-out. |

Native specialization follows an observational refinement rule. A platform
operation must preserve the reference result or checked diagnostic for the
same admitted logical input, together with the persistent representation.
For example, a compile-time feature guard selects the eligible native CRC
path. Other admitted builds use the portable reference. The native kernel
processes copied eight-byte words safely even at unaligned input addresses,
followed by checked shorter tails. The public incremental CRC remains
available.

### Checksum concatenation over a finite field

The CRC state is a polynomial remainder over the binary field `GF(2)`. Let
`Z(n, r)` denote the linear map that advances a raw remainder `r` through `n`
zero bytes, and let `R₀(X)` denote the raw contribution of byte sequence `X`
with zero initial state. The raw transition through a second sequence `Y`
satisfies the concatenation identity

```
R(r, X || Y) = Z(|Y|, R(r, X)) XOR R₀(Y).
```

The identity follows from linearity of polynomial shifting and reduction over
`GF(2)`. For four contiguous lanes `L₁ ... L₄`, initialize the first with the
incoming remainder and the others with zero. Apply `Z` to each resulting
remainder with the exact byte length of its succeeding lanes, then combine
them by XOR. This reconstructs the sequential raw remainder of the four lanes.
Induction over successive groups and the checked tail yields the same final
CRC. When both instruction features are admitted, the native implementation
folds full 1,024-byte and 256-byte groups by carryless multiplication with
fixed factors and native CRC reduction. Logical zero ranges and their checked
endpoints satisfy the same recurrence. Work is linear in the byte extent,
with constant lane state. The independent bitwise checksum oracle tests the
instruction mapping over alignments, group boundaries and zero ranges.

For the implementation mapping and guard, see
[`storage_crc32c.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/src/platform/storage_crc32c.cpp),
[checksum selection](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/storage-checksum-selection.md)
and [`paged_wire_tests.cpp`](https://github.com/gipidevdor/GlifiStore/blob/main/tests/paged_wire_tests.cpp).

### Experimental backends and end-to-end admission

Native GPU experiments accept explicitly bounded typed BIGINT or NULL inputs.
For example, the ordering experiment admits up to 100,000 rows and returns a
permutation using signed normalization, explicit NULL categories and original
ordinals as a final tie-breaker. Mapping a signed 64-bit bit pattern `u` to
`u XOR 0x8000000000000000` gives increasing unsigned order over its signed
domain, because negative values map into the lower half and nonnegative
values into the upper half, preserving order within each half. Descending
order complements the transformed value. An automatic mode can recognize
already ordered normalized keys while packing. The comparison-network stages
on admitted unified-memory Apple GPUs use barriers between dependent work.
The experimental output must match an independent CPU permutation oracle.

End-to-end latency comprises initialization, input packing, command encoding
and submission, synchronization, copying the result, and kernel execution.
For `n` independent cells, a simplified linear model gives

```
T_CPU(n) = t_cpu_setup + n c_cpu
T_GPU(n) = t_gpu_setup + n(c_pack + c_gpu + c_read)
```

If device setup is more expensive, the inequality `T_GPU < T_CPU` can hold
only beyond a workload-dependent crossover, provided that
`c_cpu - c_pack - c_gpu - c_read` is positive. Actual transfer and sorting
complexities, as well as native scheduling, may depart from this simplified
model. This motivates measurement of setup and first use, repeated calls,
synchronization and result copying. The opt-in experiments are private
kernel evaluations. Admission as a default SQL strategy requires equivalence
with the ordinary operator's result, work, diagnostic and resource contracts,
plus paired native measurements across its admitted range.

The [Apple-only decision](https://github.com/gipidevdor/GlifiStore/blob/main/docs/adr/0029-apple-only-product.md),
[platform model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/platform-boundary.md),
[Dispatch experiment](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/darwin-scheduling.md)
and [Metal ordering experiment](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/metal-bigint-order.md)
record the guard and resource contracts. File synchronization requests on
macOS establish the invoked native API and checked outcomes. Physical
power-loss durability, other Apple OS/SDKs, and separate ISA/device
qualification remain open.

## 5.5 Design an experiment that can falsify an optimization {#book_verification_empirical_method}

### Work and measured boundaries

An algorithmic lower bound accounts for the information read and the output
produced. A scan that must inspect `n` fixed-width cells and emit `k` cells
requires `Ω(n + k)` work. Reusing verified metadata may eliminate a subsequent
scan if its input, owner and logical work outcomes are preserved. A native
kernel can reduce the constant factors of a traversal, and parallel execution
can distribute its work to reduce elapsed time. Each optimization makes a
distinct empirical prediction and requires measurement at the corresponding
boundary.

Amdahl's law provides a simplified timing model. If a fraction `f` of serial
execution time `T₁` admits parallel execution over `P` participants, ideal
equal sharing yields

```
T_P ≥ (1 - f) T₁ + f T₁ / P
speedup = T₁ / T_P ≤ 1 / ((1 - f) + f / P).
```

The ideal bound assumes a fixed amount of work, zero additional overhead and
no memory-bandwidth contention. With `f = 0.9` and `P = 8`, the maximum ideal
speedup is approximately 4.71 before accounting for startup, cache misses and
synchronization. An optimization that eliminates a complete scan changes the
amount of work and requires its own complexity analysis and end-to-end
comparison. The durable transport window changes the duration of exclusive
file access across eligible I/O. Its hypothesized performance benefit concerns
read response times during concurrent commits, which requires a concurrent
workload experiment.

The native qualification workflow has four steps.

1. Fix the accepted predecessor source, candidate source, native host and
   Release build configuration. Record hashes of the exact source manifests,
   tools, binaries and experimental plan. Reconstruct the predecessor and
   candidate in separate native builds. Retain the workload shapes, repetitions,
   result and failure oracles, and durability configuration.
2. Rotate the predecessor and candidate process runs for the measured pairs
   in delta and consolidated layouts, together with the external SQL reference
   arm. Match the admitted inputs, results and operation boundaries. Measure
   preparation, cold and first-use operations, and repeated execution separately.
   Verify the exact results before accepting observations.
3. Calculate latency, throughput, peak RSS, file lengths and process-attributed
   I/O independently. Confirm the complete plan, source and binary identities,
   and outcomes with the offline validator. Retain the raw observations and
   accepted summaries.
4. Evaluate protected workload tolerances in the specified qualification
   environment. Preserve inconclusive outcomes and observed regressions so that
   subsequent experiments can address their causes.

For matched positive latency or resource observations `b_i` (baseline)
and `c_i` (candidate), the paired statistic is `median_i(c_i/b_i)`. The
corresponding percentage reduction is `100 (1 - median_i(c_i/b_i)) %`. The
minimum and maximum delimit the observed spread of paired ratios and are
sample extrema with no assigned statistical confidence level. For throughput,
the percentage improvement is `100 (median_i(c_i/b_i) - 1) %` because higher
throughput is preferable. A quotient of separately calculated medians can
differ from the median of paired ratios.

P50, P95 and P99 describe the latency distribution of operations within an
accepted observation. The recorded validator uses the ordinary sample median
for P50 and nearest-rank percentiles for P95 and P99 when the respective
sample-count minima of 20 and 100 are met. For a sorted sample of size `n`,
the latter percentile selects rank `ceil(p n / 100)`, using one-based ranks.
Equal throughput can coexist with greater tail latency. Throughput per client
remains a rate and yields insufficient information to recover individual
latencies.

The protected [native performance invariants](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/native-performance-invariants.md)
specify the qualification environment and workload cohorts. Their current
engineering tolerances are 10% for measured latency and 1% for peak RSS in
the specified cases. The general system campaign and the protected gate have
independent admission criteria and outcomes. Qualification against the
protected thresholds on an incompatible host is inconclusive.

### Earlier paired results and the retained campaign registry

The current accepted campaigns are registered in
[`engineering/benchmark-retention.json`](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/benchmark-retention.json).
The earlier two campaigns described here use native Release builds on an Apple M4 arm64
system (Mac16,3), with ten logical processors, 16 GiB RAM and Apple Clang
21.0.0, macOS build 26C91. Each ordinary system campaign accepted 355
observations across 25 profiles, with 3,386 summary rows independently
recalculated. The earlier 23 December campaign adds 100 cold-writer,
40 reclamation, 175 packed JOIN and 45 counted-rank observations to its
355 system observations, for 715 accepted timings. The later campaign adds
200 multi-table writer, 24 mixed-coordinate placement and 27 composite-index
observations to its 355 system observations, for 606 accepted timings.
Its optional checkpoint and group arms have separate admitted measurement
boundaries. The prior 22 December group/COW record of 930 observations,
including 575 dedicated timing observations and six separate native protocol
witnesses, remains in its immutable archive.

| Campaign | Measured predecessor | Integrated candidate source manifest SHA-256 |
| --- | --- | --- |
| 23 December 2026, checked census, counted directories, packed JOIN and incremental reachability | `4cf2405963b5f9bee1638f368d498d20704279dd` | `e09013a0a47f134c63c341ff4b1ebe2ed74ae6a97ca7031f5c4db53e9e0fe2a8` |
| 23 December 2026, deferred home checkpoint, independent exact-hit groups, mixed placement and pair indexes | `44b885394fc28fb303d2b00d9f654b9938e2e2eb` | `86ff91fc93eede87fb14e508849500ccdbb99b86996bfc824f88c236402b5d9f` |

[21 December report and reproduction record (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/README.md) ·
[Narrow-row report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/README.md) ·
[Alternating-placement report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-alternating-placement-2026-12-22/README.md) ·
[Compact-redo and source-reuse report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/b8a1b470f6a4288131d9521fc84cdfb6b6864d5b/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/README.md) ·
[Durable-prefix report and reproduction record (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/09592a75dd59c50775326f46dcb464c738d22ab7/engineering/evidence/native-v3-durable-prefix-2026-12-22/README.md) ·
[Group/COW report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md) ·
[Checked-rank and reachability report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md) ·
[Deferred-home and independent publication report and reproduction record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md) ·
[Complete 606-observation report](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/results.md)

### Demonstration A. Separate read tails from write throughput

The mixed-client profile of 21 December uses 10,000 rows, eight clients and
32 attempts per client, with three measured pairs. The selected medians
below come from `paired-summary.csv` and the full report. GlifiStore writers
acknowledge each complete durable commit after main-file installation and WAL
retirement. The matched reference rate includes its final checkpoint, with
its corresponding operation acknowledgment boundary during WAL operation.

| 21 December, mixed | Delta previous → candidate | Consolidated previous → candidate | External reference |
| --- | ---: | ---: | ---: |
| Read completion P99 (µs) | 91,750.417 → 393.333 | 67,618.375 → 634.667 | 134.083 |
| Paired P99 ratio [min, max] | 0.004287 [0.003389, 0.009506] | 0.009386 [0.005538, 0.009774] | — |
| Writer throughput including checkpoint (op/s) | 62.06 → 60.90 | 59.49 → 61.49 | 248.31 |
| Process peak RSS (MiB) | 11.234 → 10.484 | 13.906 → 12.297 | 7.750 |

For the delta layout, the quotient of the reported P99 medians is approximately
`91,750.417 / 393.333 = 233.3`. The decrease in mixed-workload read-tail latency
accompanies a writer rate of approximately 61 durable operations per second.
The consolidated layout exhibits the same direction of improvement in read
latency, with a similarly modest change in writer throughput. The integrated
paired experiment is consistent with the hypothesis that read overlap reduces
waiting during eligible I/O. Estimating the specific contribution of the
overlap path requires an additional experiment that isolates that change.

The 22 December campaign retains mixed and read-only profiles as controls.

| 22 December, clients | Delta previous → candidate | Consolidated previous → candidate | External reference |
| --- | ---: | ---: | ---: |
| Mixed read completion P99 (µs) | 523.959 → 596.500 | 669.541 → 649.375 | 119.292 |
| Writer throughput including checkpoint (op/s) | 63.40 → 65.35 | 63.69 → 62.57 | 250.72 |
| Read-only throughput, eight clients (op/s) | 295,149 → 296,781 | 246,818 → 237,739 | 361,859 |
| Read-only P99 (µs) | 129.750 → 142.667 | 164.208 → 187.125 | 89.208 |

Independent campaigns can sample different native execution schedules even
on an identical host. In the 22 December campaign, the candidate exhibits a
higher mixed delta read-tail median and lower read-only consolidated throughput
than its paired predecessor. Both read-only P99 controls also increase. The
joint observation of throughput and latency exposes these changes. Fixed
acknowledgment boundaries and the original client profiles are important to
subsequent tail-latency and durable writer measurements.

The 22 December dedicated group campaign stages 64 disjoint updates at two
table scales, with one, two, four or eight participants. Each arm has
five independent observations. Under eight participants, the optional
group and COW modes change the following medians compared with the
ordinary candidate, using complete operation and final checkpoint time.

| Rows | Ordinary writer op/s | Group + COW writer op/s | External reference op/s | Physical generation delta, ordinary → group + COW |
| ---: | ---: | ---: | ---: | ---: |
| 10,000 | 72.22 | 336.08 | 237.74 | 64 → 8 |
| 100,000 | 39.92 | 69.50 | 245.79 | 64 → 8 |

The generation witness establishes exactly eight acknowledged compatible
updates per publication in the captured rounds. At 100,000 rows, commit
submission P50 decreases from 50.013 to 11.749 ms, against 17.881 ms in
the external reference arm. Process-attributed writes decrease from
9,961,472 to 1,998,848 bytes, compared with 1,904,640 reference bytes.
The complete throughput includes the cold checked-catalog extent
measurement. Preparation P95 remains about 818 ms in this historical
shape, which motivates the next checked census refinement.
The reference arm accounts for waiting at its single-writer gate in
submission and complete operation latency. The four participant counts,
singleton overhead controls and independent post-reopen value checks
are retained in the [group campaign](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/group-cow-results.md).

The 23 December cold-writer campaign preserves the same 64 writes and
acknowledgment boundary. First-round preparation and total throughput
measure different effects of the new checked census.

| Rows and mode, eight writers | First preparation before → after (ms) | Complete writer op/s before → after | External reference op/s |
| --- | ---: | ---: | ---: |
| 10k, group + COW | 81.181 → 2.462 | 336.04 → 559.92 | 235.40 |
| 100k, ordinary | 818.851 → 21.064 | 41.28 → 86.29 | 249.77 |
| 100k, group + COW | 818.365 → 20.378 | 69.91 → 544.31 | 249.77 |

The 100k group profile retains eight publication generations and
1,998,848 process-attributed written bytes. Its first-round median falls
by a factor of about 40.2, and the complete paired throughput improves by
7.813×. The warmed singleton preparation and ordinary mixed-writer
profiles keep different admission and synchronization boundaries. They
remain important controls. The 100k singleton group preparation median
increases from 108.25 to 178.75 µs. The
[cold-writer report](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/cold-writer-results.md)
retains all 100 independent observations, while the separate native
census witness verifies an exact index-read reduction on 2,048 sorted keys
from 4,100 physical read requests to four, with six total requests through
the first public SQL preparation boundary.

### Demonstration B. Compact layout and reopen at scale

The 22 December 1,000,000-row × 30-column profile separately measures file
extent, peak process residency, complete commit and clean reopen.

@image html book-verification-empirical.svg "Figure 5.3. Historical logical main-file extent medians, 22 December 2026 narrow-row campaign. Bar lengths are linear in MiB."

[Open Figure 5.3 at full size](book-verification-empirical.svg)

| 22 December, 1,000,000 × 30 | Delta previous → candidate | Consolidated previous → candidate | External reference |
| --- | ---: | ---: | ---: |
| Main-file logical extent (MiB) | 193.188 → 143.344 | 323.125 → 273.281 | 89.723 |
| Attributed writes per logical byte | 3.775 → 3.121 | 6.718 → 6.063 | 0.881 |
| Process peak RSS (MiB) | 14.672 → 14.453 | 15.203 → 15.031 | 11.891 |
| Commit and checkpoint (ms) | 651.212 → 603.991 | 673.973 → 611.823 | 122.812 |
| Clean reopen (ms) | 6.020 → 0.349 | 3.892 → 0.401 | 0.998 |
| Complete prescribed loading (rows/s) | 282,746 → 287,984 | 200,187 → 203,857 | 295,803 |

From the displayed medians, the reduction in the delta main-file extent is
approximately `100 × (193.188 - 143.344) / 193.188 = 25.8%`. The corresponding
paired ratio in the retained summary is 0.741993. The reduction in the
consolidated extent is approximately 15.4%. These measurements represent the
logical length of the main file. The report separately quantifies allocated
physical storage and process-attributed writes. These distinctions are relevant
on APFS when creating, transferring and reclaiming WAL and main-file extents.

The delta clean-reopen duration decreases by a factor of about 17.25 between
the medians. Paired reopen ratios are 0.061 [0.058, 0.071] for delta and
0.103 [0.079, 0.140] for consolidated. Admission of an existing empty WAL
defers synchronization of the handle to the first otherwise-admitted write,
before the write arms its WAL. Quantifying this deferred cost requires a
separate end-to-end experiment on the first write after reopen. Commit and
checkpoint in the million-row delta fixture take approximately 0.60 seconds,
compared with 0.123 seconds in the reference arm. The integrated candidate
reduces attributed writes and peak RSS under this profile, with a substantial
remaining difference in durable commit latency.

### Demonstration C. A specific query and a large-payload control

In the profile with 10,000 TEXT-key rows, twenty attempts and ranges of up to
32 rows, ordered range P50 falls from 3,022.792 to 70.750 µs in delta and from
3,076.854 to 71.209 µs in the consolidated layout. The query sequence can
reuse a validated monotone primary-key order on its exact immutable owner.
The reference range P50 is 17.604 µs. The initial validation of the monotone
order retains its own work and diagnostic obligations. For repeated direct
TEXT lookups, the delta hit P50 is 31.896 µs compared with 7.208 µs in the
reference arm.

The large-payload control comprises a 1 GiB logical TEXT dataset distributed
across 32 independent 32 MiB partitions. On 22 December, complete scan time,
including reopen and verification, decreased from 1.250 to 0.451 seconds in
delta and from 3.333 to 1.368 seconds in the consolidated layout. The reference
elapsed time was 0.450 seconds. Consolidated loading increased from 14.605 to
16.287 seconds, and peak RSS increased from 55.203 to 56.391 MiB. Each arm
contributes one observation at this scale. The dataset fits within physical
RAM and operating-system caching remains in effect. Additional repetitions
are necessary to estimate variability. The full report includes process-attributed
energy and write bytes. Direct device energy and traffic would require a
dedicated measurement.

The analytical control samples 100,000 rows. Complete nonindexed ordering
P50 is 23.312 ms in delta and 25.075 ms in the consolidated layout, compared
with 33.778 ms in the reference arm. Grouped JOIN P50 is 29.407 ms and
30.998 ms respectively, compared with 23.481 ms. Consolidated analytical
peak RSS increases from a predecessor median of 28.781 to 37.312 MiB, with a
paired ratio of 1.296 [1.003, 1.299]. These differences motivate independent
operator-level investigations of execution and allocation costs.

The preceding historical tables reproduce selected accepted observations.
An earlier architectural refinement
separates SQL preparation from commit. In that experiment,
at 100,000 rows, direct singleton UPDATE preparation reaches 76.875 µs
in the delta arm from 43.673 ms, with total durable latency of 11.665 ms
from 56.127 ms. The bounded 32-key range UPDATE reaches 0.624 ms for
preparation and 14.127 ms including commit, compared with 60.321 and
108.772 ms in the predecessor. The independent reclamation probe lowers
the paired median wall ratio to 0.608 at 100,000 rows by reusing the checked
live census. The complete profiles, resource measurements, residual bulk
mutation gaps and uncertainty are in @ref performance and
@ref performance_results.

The 22 December dedicated compound JOIN campaign revisits the paged matching
path at 20,000 rows per input. The ordered `USING` workload returns all
37,646 matching pairs. Its P50 decreases from 337.455 to 29.400 ms in
delta and from 337.702 to 30.542 ms in consolidated, compared with
28.334 ms for the external reference. The paired speedups are 11.459×
and 11.067×. The `NATURAL` workload returns 18,823 pairs, with candidate
medians of 16.937 and 18.132 ms, compared with reference 20.886 ms.
The `USING` peak RSS decreases from 24.141 to 23.375 MiB and from
28.109 to 27.266 MiB (reference 21.094 MiB). The bounded right-key and
ordinal arrays reuse existing operator memory credit and exact comparison
accounting. Eligible direct BIGINT projections also reuse the compact
sort payload. Small and ordinary JOIN shapes continue to have mixed
results. The ordinary grouped JOIN at 100,000 rows in that campaign
remained slightly slower than its paired predecessor in both product layouts.
[Compound JOIN campaign](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/compound-results.md).

The current packed JOIN campaign separately measures a three-relation
query with a direct derived source and two small dimension inputs. All
result labels and cells are checked against an independent arithmetic
oracle. The seed belongs to a separate process, and each compared query
process opens an exact copy of the committed files. Repeated queries use
the same bounds. The measured first query and the ordinary system profile
with varying windows retain separate latency boundaries.

| Source rows, matched output | Delta warm before → after | Consolidated warm before → after | External reference |
| --- | ---: | ---: | ---: |
| 100k, repeated 32-row window (µs) | 22.71 → 15.62 | 22.42 → 15.67 | 17.62 |
| 10k, 4,096 rows (ms) | 7.496 → 4.509 | 7.549 → 4.692 | 0.726 |
| 100k, 4,096 rows (ms) | 12.826 → 10.337 | 15.868 → 12.600 | 0.726 |

At 100k the first narrow query still takes 6.789 and 9.656 ms in delta
and consolidated respectively, compared with 66.33 µs for the reference.
At 10k the wide query's process-attributed writes decrease from 6.56 to
4.30 MiB across the complete sequence of one cold query, two warmups and
seven timed queries. Peak RSS for the repeated narrow 100k profile is
7.422 and 7.688 MiB against 6.547 MiB. A separate nullable derived
expression controls conservative type admission. The 175-observation
[packed JOIN report](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/packed-join-results.md)
retains the paired spreads, physical resource counters and original
timed boundaries. General operator planning and repeated binding remain
open.

### Demonstration D. Separate independent writer admission from durability batching

The later two-table campaign measures 200 independent observations across
eight fixtures and five arms. Each fixture consists of two three-BIGINT
tables and 32 point UPDATEs. The stale-membership scenario inserts and
deletes independent rows after each preparation round. The prior
group+COW arm and candidate group+COW arm share the synchronous durable
boundary, allowing the effects of cross-table group admission and exact-hit
revalidation to be compared. A separate candidate arm enables bounded
deferred home checkpoints, retaining COW fallback. It records both
acknowledgement throughput and complete throughput including the explicit
checkpoint, as well as the pre-checkpoint WAL extent. The serial-reference
adapter includes its own write gate; every final row is checked
independently outside the timing.

| Two tables, 100k rows each | Prior group+COW UPDATE/s complete | Candidate group+COW | Candidate group-deferred | Reference |
| --- | ---: | ---: | ---: | ---: |
| 8 writers, steady | 76.49 | 328.06 | 377.98 | 248.72 |
| 8 writers, stale membership | 65.95 | 170.86 | 240.38 | 204.08 |
| 1 writer, steady | 75.82 | 77.45 | 139.74 | 236.97 |
| 1 writer, stale membership | 27.82 | 27.14 | 52.62 | 85.92 |

In the eight-writer steady case the candidate group+COW/prior group+COW
median paired throughput ratio is 4.239×. The incremental contribution of
the deferred mode to complete throughput is a paired 1.157×. Its median
acknowledgement throughput is 410.87 UPDATE/s; the final checkpoint
takes 6.790 ms with 144 KiB of redo pending before the checkpoint.
The median peak RSS is 15.00 MiB against 9.97 MiB for the reference.
The stale-membership candidate records zero UPDATE conflicts across all
observations, while the preceding modes record 32. The eight-participant
candidate uses four physical UPDATE publications. Independent structural
mutations are counted separately for generation accounting and included
in the elapsed throughput boundary. The single-participant controls
show persistent reference throughput advantages.
[Multi-table observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/multi-table-results.md).

### Demonstration E. Measure the physical cost of a new strategy

Two further matched campaigns separate physical storage costs from
successful lookup and placement latency. The 27 composite-key observations
cover 1k, 10k and 100k rows with three nonnullable BIGINT columns. The
declared tuple point hit at 100k moves from 37.069 ms to 27.417 µs against
7.000 µs in the reference. The missed tuple still takes 12.608 ms against
0.0056 ms. Loading takes 100.960 ms, compared with 87.545 ms in the prior
source and 77.745 ms in the reference. The main-file extent increases
from 5.797 to 8.500 MiB against 2.875 MiB. Key-changing UPDATE preparation
takes 112.527 ms against 83.816 ms before and 0.0203 ms in the reference.
The separate durable and RSS indicators establish the remaining costs
of full logical replacement and authoritative absence.
[Composite-index observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/pair-results.md).

The 24 mixed-coordinate placement observations measure the explicit second
consolidation after a 32-row append, with setup and mutation excluded.
At one million rows × eight columns, all 558 clean groups retain
their qualified references, every original row version is unchanged,
latency moves from 1,350.034 to 247.518 ms and file growth from 4,838
to 11 pages. The process-attributed writes decrease from 302.516 to 0.238
MiB. Peak RSS increases from 14.672 to 17.031 MiB. The 7,199-row control
crosses the packed geometry boundary; both arms rebuild their segment
with 43 additional pages, and the complete row and locator oracles pass.
The ordinary full validation scan remains part of the measured incremental
operation. These exact proofs constrain the physical optimization while
leaving the costs of earlier mixed mutation, variable-width coordinates
and adaptive scheduling to other experiments.
[Mixed-placement observations](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/mixed-results.md).

## 5.6 Verification as a layered argument {#book_verification_assurance}

GlifiStore adopts an assurance process inspired by DO-178C. Each requirement
has a stable identifier, authoritative specifications and traceability to
implementation, tests and evidence. The
[assurance record](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/project.json)
encodes these relationships and identifies the open gates. The architecture
models express guarded transitions, invariants, refinement obligations and
expected errors. Verification combines complementary methods, each addressing
a defined aspect of those contracts.

| Question | Existing verification approach |
| --- | --- |
| Does one primitive preserve its mathematical contract? | Unit and property tests for scalars, checked codecs, row/column blocks, checksum oracles, and ownership primitives. |
| Do operators return the exact relational result and first checked error? | Native SQL, relational integration, paged operator coordinate tests, SQL logic fixtures and ordinary-versus-accelerated controls. |
| Can concurrent observers reach inconsistent values? | Controlled publication and writer-conflict schedules, bounded parallel exact-once tests, deterministic durable-overlap and other race fixtures, then ThreadSanitizer. |
| Are storage failure outcomes consistent? | Dedicated fault-engine tests inject partial writes, synchronization and allocation failures, compare outcomes and recover with the allowed before/after state. The fault implementation is compiled separately from the production owner. |
| Are memory and arithmetic accesses safe in tested cases? | ASan/UBSan, static analysis, checked size arithmetic and fuzz harnesses for SQL frontend and paged file parsing. |
| Does the build preserve intended source/tool contracts? | Official grammar provenance/reproducibility checks, mandatory pinned formatting, public-header self-containment, CPP policy, native platform admission, dependency and installed consumer smoke checks. |
| Does a performance-driven change preserve the baseline? | Exact independent result and mutation oracles, paired Release observations, offline replay and protected workload qualification. |

SQL text and bound values, `.gsdb` and WAL bytes, grammar and workflow inputs
cross distinct admission boundaries. Safety arguments must identify the owners
of mutable and immutable state, the authority to perform transitions, the
checked arithmetic that establishes valid ranges, and how partial progress
maps to a checked public outcome. The evidence has the scope of its method.
A successful Doxygen build validates publication generation, and a static
assurance check validates the record's consistency. A passing fault fixture
witnesses the allowed state transition at the tested failure cut. Controlled
race fixtures and dynamic race detectors examine particular instrumented
executions.

The preceding deferred-home campaign verifies the following measured boundaries and
its exact Release and model outcomes.

| Verification or measurement profile | Later 23 December 2026 retained outcome |
| --- | --- |
| Native Release | 129/129 tests and installed consumer passed. |
| Native ASan/UBSan | 129/129 final tests and installed consumer passed. |
| Static analysis | All enabled final native targets and dedicated probe checks passed with LLVM 23.1.7. |
| Instrumented coverage | 129/129 tests, 146 correctly attributed raw profiles, 49 separate executable scopes. Per-source and changed mapped-branch observations retained. |
| ThreadSanitizer | 49/49 native inventory cases passed, including the reference concurrency profiles. |
| Deferred-home group TSan supplement | Two full four-group schedules, zero conflicts, exact all-cell and reopen checks, zero race diagnostics. |
| Bounded native fuzzing | 10,000 SQL frontend and 594 paged-file runs, including explicit deferred prefix and composite-index seeds; zero failure artifacts. |
| Finite deferred checkpoint transition model | 181 states and 457 transitions explored under its admitted finite abstraction. |
| Protected native performance admission | Inconclusive, host build 26C91 differs from pinned 26B131. |
| General paired system campaign | 355 accepted observations, 25 profiles and 3,386 summary rows independently recalculated. |
| Dedicated multi-table writers | 200 observations accepted, complete row and reopen oracles. |
| Dedicated mixed-coordinate consolidation | 24 observations accepted, complete typed row, locator and retained-group oracles. |
| Dedicated physical pair-index campaign | 27 observations accepted, complete independent final cell and order checks. |
| Total accepted timing observations | 606. |

The [retained verification and measurement record](https://github.com/gipidevdor/GlifiStore/blob/88e0d233f87a8a6aced32d72fda8927cdc5b089a/engineering/evidence/native-v3-deferred-home-2026-12-23/README.md)
binds the source manifests, finite model, native fault and release
experiments and exact observations. The matrix of ordinary durable
settings retains the mixed writer gap and million-row commit and
checkpoint cost. Its optional group/deferred measurements have separate
premises, so the accepted system matrix and the protected admission
remain distinct empirical contracts.

The preceding checked-rank and reachability campaign retains the following
integrated checks for its measured source identities.

| Verification profile | Earlier 23 December 2026 retained outcome |
| --- | --- |
| Native Release | 126/126 final tests and installed consumer passed. |
| Native ASan/UBSan | 126/126 final tests and installed consumer passed. |
| ThreadSanitizer | All 46 distinct final inventory cases passed, including the native-format fixture. |
| Native static analysis | All enabled targets passed with LLVM 23.1.7 after ownership extraction correction. |
| Coverage | 126/126 final tests, 49 separately measured executable reports and 143 profiles. |
| Bounded fuzzing | 10,000 SQL, 906 ordinary paged-file and 6,142 counted-directory executions passed. |
| Protected native performance admission | Inconclusive, host build 26C91 differs from pinned 26B131. |
| General paired system campaign | 355 accepted observations, 25 profiles and 3,386 summary rows independently recalculated. |
| Dedicated cold-writer campaign | 100 timing observations accepted. |
| Dedicated reclamation campaign | 40 timing observations accepted. |
| Dedicated packed JOIN campaign | 175 timing observations accepted. |
| Dedicated counted-rank campaign | 45 timing observations accepted. |
| Native requested-read witnesses | Independent checked census and reclamation I/O observations. |
| Total accepted timing observations | 715. |

The exact logs are linked in the
[retained checked-rank and reachability correctness and measurement record](https://github.com/gipidevdor/GlifiStore/blob/e4eaa61778a197b414dfc7f7d25bacf2b0c3286d/engineering/evidence/native-v3-checked-rank-reachability-2026-12-23/README.md).
The distinct [22 December group/COW record](https://github.com/gipidevdor/GlifiStore/blob/44b885394fc28fb303d2b00d9f654b9938e2e2eb/engineering/evidence/native-v3-group-cow-2026-12-22/README.md)
contains its own 930 observations, six separate native COW witnesses,
125/125 final Release and ASan/UBSan tests and 45 distinct TSan cases.
The test count pertains to the recorded configuration and source identity.
The accepted system campaign and inconclusive protected admission concern
separate experimental contracts.

### Run the verification workflow

The repository exposes native verification profiles through `scripts/dev.sh`.
The normal sequence includes the pinned formatter and its check, repository
verification, race detection and static analysis. Coverage and fuzz profiles
exercise further bounded verification contracts.

```sh
scripts/dev.sh format
scripts/dev.sh format-check
scripts/dev.sh verify
scripts/dev.sh races
scripts/dev.sh analyze
cmake -P scripts/check-documentation.cmake
```

Reproduction of the empirical results uses the commands recorded alongside
the exact candidate patch, predecessor revision and build manifests. The
following invocation illustrates the paired campaign driver after preparation
of the two native Release builds with the recorded configuration. Set the
paths to the controlled checkouts, builds and a new output directory. The
validator checks the recorded identities, plan and observations before
accepting the statistics.

```sh
python3 -B engineering/paired_system_campaign.py run \
  --prior-source "$PRIOR_SOURCE" --prior-build "$PRIOR_BUILD" \
  --candidate-build "$CANDIDATE_BUILD" --scratch /private/var/tmp \
  --output "$ITERATION/paired-results" --mode full --large-mib 1024
python3 -B engineering/paired_system_campaign.py verify \
  "$ITERATION/paired-results" --prior-source "$PRIOR_SOURCE"
python3 -B engineering/paired_system_report.py "$ITERATION/paired-results"
```

For complete reproducibility, see the
[21 December exact commands (immutable Git archive)](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-compact-overlap-2026-12-21/commands.txt)
[narrow-row exact commands](https://github.com/gipidevdor/GlifiStore/blob/07b0ef413875d81167f2eb060b1f56134d8b42a4/engineering/evidence/native-v3-narrow-text-durability-2026-12-22/commands.txt)
[alternating-placement exact commands](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-alternating-placement-2026-12-22/commands.txt)
and [compact-redo exact commands](https://github.com/gipidevdor/GlifiStore/blob/main/engineering/evidence/native-v3-compact-redo-reuse-2026-12-22/commands.txt),
including the configurations and protected performance gate. Run latency and
resource measurements on otherwise quiescent native hardware before the
instrumented builds. Keep only the two latest accepted benchmark campaigns
listed in the retention registry, with previous observations linked through
immutable archive revisions. Correctness/fault evidence has its own retention
value. Clean bounded scratch fixtures, temporary worktrees and regenerable
build output after retaining the required evidence.

### What stronger claims would require

The mathematical arguments derive necessary or sufficient conditions for
specific guards and transitions under the stated assumptions about ownership,
range bounds, ordered work charges and atomic observations in C++. A proof of
all implementation paths would require comprehensive refinement and
interleaving analysis. Native tests and paired observations provide evidence
for their recorded inputs and execution schedules. Stronger claims concerning
fairness, wait-freedom, starvation, complete SQL:2023 conformance, physical
power-loss durability or additional Apple architectures and device families
require independent qualification within their respective scopes. Tool
qualification, independent verification, assignment of a software level and
demonstrated MC/DC coverage remain open in
[the assurance approach](https://github.com/gipidevdor/GlifiStore/blob/main/docs/assurance.md).

## Bounded predicate and independent pipeline verification

The preceding 23 December campaign retains 621 accepted native observations, including
355 ordinary system observations and eight independent diagnostics. The source
manifest and retained patch reproduce the exact measured and verified code.

| Profile | Native outcome |
| --- | --- |
| Release and installed consumer | 129/129, consumer passed |
| ASan/UBSan and installed consumer | 129/129, consumer passed |
| ThreadSanitizer | 49/49 integrated cases plus two admitted range group-deferred witnesses |
| Static analysis | All enabled native targets passed |
| Instrumented coverage | 129/129, 146 profiles, 49 separate executable scopes |
| Bounded native fuzzing | 10,563 runs, zero failure artifacts |
| COW finite transition abstraction | 291 states, 740 transitions |
| Protected native performance admission | Inconclusive, host 26C91 differs from 26B131 |

The per-source and per-function collection retains changed mapped branch directions
with zero counts. Shared source mappings remain separate across executable scopes.
No global coverage percentage or MC/DC conclusion is inferred.

[Bounded predicate campaign](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-bounded-predicate-2026-12-23/README.md).

## Erasure, consuming publication and projected-range verification

The preceding campaign retains 765 accepted observations, including 355 ordinary system measurements and eight alternating diagnostic observations. The [exact source and measurement record](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md) binds both source inventories and each operation boundary.

| Profile | Native outcome |
| --- | --- |
| Release and installed consumer | 131/131, consumer passed |
| ASan/UBSan and installed consumer | 131/131, consumer passed |
| ThreadSanitizer | 51/51 integrated cases plus exact mixed structural schedule witnesses |
| Static analysis | All enabled native targets passed |
| Instrumented coverage | 131/131, 148 profiles in 49 separate executable scopes |
| Bounded fuzzing | 10,769 executions, zero failure artifacts |
| COW finite transition abstraction | 291 states, 740 transitions |
| Protected native performance admission | Inconclusive, host 26C91 differs from 26B131 |

Changed-source review records 328 binary/file summaries, 1,120 mapped changed-function records and 2,400 changed-region branch records with a zero-count direction. The detailed owner-specific tables retain these gaps. Their shared source mappings have separate coverage scopes. Two metadata-only placement regressions retain exact predecessor rejection, checked successor descriptors, pinned rows and reopen witnesses.

[Preceding verification and full measurements](https://github.com/gipidevdor/GlifiStore/blob/189874f1e7c71f7783b82c4f9c540b000d3f7851/engineering/evidence/native-v3-erasure-range-bulk-2026-12-23/README.md).


## Automatic small redo, checked pair preparation and typed range verification

The [preceding native campaign](https://github.com/gipidevdor/GlifiStore/blob/96df6ca639d4dd1dd84b3ba636d48eabe1f3564f/engineering/evidence/native-v3-sparse-pair-typed-range-2026-12-23/README.md) binds the exact published
predecessor and measured production, verification and benchmark support
inventories. The 759 accepted local observations include the ordinary
25-profile matrix, three dedicated campaigns and eight alternating large-data
diagnostics on the same native host.

| Profile | Native outcome |
| --- | --- |
| Release and installed consumer | 131/131, consumer passed |
| ASan/UBSan and installed consumer | 131/131, consumer passed |
| ThreadSanitizer | 51/51 integrated cases, final comparison and format subset 10/10 |
| Static analysis | All enabled targets passed |
| Instrumented coverage | 131/131, 148 profiles in 49 separate executable scopes |
| Bounded fuzzing | 10,515 executions, zero failure artifacts |
| Protected native performance admission | Inconclusive, host 26C91 differs from 26B131 |

Changed-source review records 292 separate binary/file summaries, 448 mapped
changed-function records and 1,655 changed-region branch records with a zero
count direction. The owner-specific reports retain the exact mapped gaps.
Physical power-loss qualification, independent assurance and broader operator
coverage remain open.

## Dense index leaves, checked absence, terminal JOIN and sparse maintenance

The [native verification record](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/README.md)
and [full paired report](https://github.com/gipidevdor/GlifiStore/blob/ba8b2b3008e06da142f4d29eda876a077d94acbc/engineering/evidence/native-v3-dense-leaves-fold-release-2026-12-26/results.md)
keep the previous implementation, candidate and external reference boundaries
individually visible. Admission requires the checked identity of each measured
owner, evidence for the selected query or storage shape, and exact outputs.

- Dense private index construction preserves signed endpoints, leaf splits,
  fallback order and existing publication and checkpoint barriers.
- An unproved cold compound absence retains the full authoritative walk.
  Cursor-local bounds and record-page reuse preserve each reached error and
  the original logical page and row debit.
- A terminal grouped JOIN can discard member coordinates only when the
  completed fold and representative rows supply every subsequent consumer.
  Ordinary debit, overflow order and output identities remain independent checks.
- Explicit sparse deallocation checks both durable anchor graphs. Its retained
  snapshot control and every-cell oracles on separately reopened files are
  independent from physical allocation and maintenance wall time. Checkpoint
  alone serves as the unchanged-image storage control.

The [native release model](https://github.com/gipidevdor/GlifiStore/blob/main/docs/spec/models/v3-unreachable-space-release.md)
keeps logical authority separate from filesystem hole accounting. Physical
power-loss testing, exhaustive crash and writer schedules, general retirement
ledgers and qualification on the prescribed native performance host remain
separate obligations.

## Adaptive group admission, checked census, projected JOIN and reclamation verification

The [native qualification record](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/README.md)
and [complete 887-observation report](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/results.md)
bind both exact native source inventories and benchmark support sources.
The candidate production manifest has SHA-256
`f1f7b5b0ccaff973bc458acdda2ec828328689e54597be949cbe8123133c1f53`.
All 524 dedicated observations replay against the retained populations,
commands, binary link identities and summary statistics. The ordinary
system matrix retains 355 accepted observations across 25 profiles and
3,386 independently recalculated summary rows. Eight further observations
retain the alternating 1-GiB diagnostic separately from the ordinary matrix.

| Dedicated population | Accepted observations | Checked outcome |
| --- | ---: | --- |
| Adaptive bounded writers | 240 | Complete cells, exact membership, independent final checkpoint and reopened relations |
| Projected JOIN | 180 | Independently calculated ordered cells, matched seeds and four query shapes |
| Compound census | 72 | Cold reopen and retained-checkpoint admission, exact reopened relations and mutation results |
| Dense reclamation | 32 | Exact canonical bytes, pinned-reader rejection and equal selected credits, including eight small diagnostic observations |

Verification exercises the successful overlapping group schedule and
participant lifetime, same-leaf successor with exact logical work, signed and
tied keys, inverted traversal, wrong RowId and malformed inline carriers.
The tests also cover pinned predecessors, reopened successors, broad
projected-reader admission, queue and storage fault outcomes, and dense
reachability capacity and address invalidation.

| Final native verification profile | Outcome |
| --- | --- |
| Release and installed consumer | 131/131, consumer passed |
| ASan/UBSan and installed consumer | 131/131, consumer passed |
| ThreadSanitizer | Initial 50/51, one timeout. Final engine selection 16/16 and isolated selection 2/2, including the timed-out case at 46.88 s |
| Static analysis | All enabled native targets passed |
| Instrumented coverage | 131/131, 148 profiles in 49 separate executable scopes |
| Bounded fuzzing | 10,481 executions, zero failure artifacts |
| Protected native performance admission | Inconclusive, host 26C91 differs from 26B131 |

Changed source branch directions with zero counts remain explicit in the
[owner-specific coverage review](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/checked-coverage-residual-review.md),
including registration retry exhaustion, successor-path identity guards,
projected-reader admission rejections and reachability set eviction.

The native [measurement reproduction script](https://github.com/gipidevdor/GlifiStore/blob/0bc7d66e3e0ce38bf74ebaa8e69a25807858180d/engineering/evidence/native-v3-adaptive-group-census-join-2026-12-23/reproduction-measurements.sh)
checks the exact prior and candidate source, verification and support manifests,
then binds freshly linked probes before timing. The retained dedicated raw
observations can be replayed independently of the temporary native binaries.
The ordinary 1-GiB consolidated complete load measures 5.369→7.949 s.
The four independent alternating diagnostic pairs give a median paired
ratio of 0.9949 (range 0.6378–1.0064), with identical median attributed
writes. The complete report retains both results.
The local evidence does not establish exhaustive interleaving coverage,
physical power-loss retention, independent assurance or the protected host
qualification.

@ref book_storage "← Chapter 4" · @ref book_contents "Book contents" · @ref book_tooling "Chapter 6 →"
