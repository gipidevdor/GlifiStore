# Storage and Foundation operational models

This document instantiates the notation and interpretation rules of the
[operational model](../operational-model-v1.md). For each component,
`M_c = (Q, D, Sigma, ->, Q0, Inv, Out)` is a labelled transition system, with
orthogonal mode vector `m`. A transition is written
`(q, d, m) --call/outcome--> (q', d', m')`; the tables expose its guard and
actions. `Q` is a finite control abstraction; data, file contents and execution
histories in `D` do not thereby become finite.

**[I]** identifies a source-derived description of the current implementation,
including its required calling discipline. It is not a discharged refinement
proof. **[P]** identifies a proposed verification or future implementation
obligation. `ok(v)` and `err(code)` denote `std::expected` outcomes, not exceptions.
Allocation of error messages and other uncovered resource paths can still throw;
the [C++23 policy](../../development/cpp23-policy.md) defines that limitation.

A caller precondition is different from an implemented guard. Where an operation
requires a live span, external serialization or a still-owned handle, this model
does not invent an `err(...)` transition for its violation. Such misuse can cause
an OS error, a resource leak, a data race or undefined behavior in the actual code.
Transient states below identify ordered code/OS-call boundaries; they are not
additional public API states.
Table rows abbreviate sequential code guards; if several rejection conditions
hold, the implementation's documented/source order determines the first outcome.
For each component, `Sigma` is the stated event set, and `Out` is its ordinary,
`Expected`, exceptional and lifetime outcomes. `Inv` consists of the numbered
**[I]** predicates below, under the stated protocol. Numbered **[P]** obligations
are separate from `Inv` and are not assumptions of the implemented model.
`NoHandle` / `Rejected` is a terminal failed-creation result, not a usable object;
a new factory request starts a new instance of that creation model. Modes and
representation invariants are admitted only after their corresponding guards.

## Native file and VFS

**[I] Sources:** [NativeFile facade and sync_parent](../../../src/vfs/native_file.hpp),
[Darwin owner](../../../src/platform/darwin_file.hpp). The
[platform refinement](platform-boundary.md) and [Apple-only admission](apple-only-admission.md)
specify the single native macOS backend and its ownership composition.

`Q = {Unopened, Opening, Owned, Locking, Operating, Releasing, Dead}`.
`Q0 = {Unopened}`. `D` contains the native descriptor/handle, path, operation
offset/span and partial-transfer count, together with the environment's bytes,
locks and OS outcomes. Modes are `backend=Darwin` and
`ownership in {unlocked, exclusively_locked}`. The code does not store the latter
mode as a separate field; it records the successful lock acquisition abstractly.

| Event and source state | Guard / action | Outcome and target |
| --- | --- | --- |
| `open(path)` from `Unopened` | Darwin first attempts exclusive creation, then acquires and checks a regular existing descriptor on `EEXIST`. | New/existing regular file gives `ok(true/false) -> Owned`; wrong descriptor kind gives `err(invalid_argument) -> Unopened`; native failure gives `err(io) -> Unopened`. A created file can remain after a later factory failure. |
| `open_existing(path)` from `Unopened` | Attempt acquisition without following a final symlink and admit only a regular descriptor. | Regular file gives `ok(true) -> Owned`; absence gives `ok(false) -> Unopened`; kind rejection and native errors follow the same admission contract. |
| `lock()` from `Owned` | Try the nonblocking exclusive native lock. | Success sets the abstract lock mode; contention returns `err(busy)`; another native failure returns `err(io)`. The owned handle remains. |
| `size()` from `Owned` | Query the OS; reject a negative native file size. | `ok(size)`; `err(io)` or `err(corruption)`; no local ownership change. |
| `read(offset, span)` from `Owned` | Caller provides live writable storage and representable offset/range. Repeated transfers advance `completed`; `EINTR` retries. | Full completion gives `ok`; zero transfer before completion gives `err(corruption)`; native failure gives `err(io)`. A failed read may have filled a prefix of the span. |
| `write(offset, span)` from `Owned` | Caller provides live readable storage and representable offset/range. Repeated transfers advance `completed`; `EINTR` retries. | Full completion gives `ok`; zero transfer gives `err(io)`; another native failure gives `err(io)`. Failure may follow a written prefix. |
| `resize(n)` / `sync()` from `Owned` | Request native resize / synchronization; file sync requests `F_FULLFSYNC` with `EINTR` retry. | `ok` or `err(io)`; this class has no poison bit. Failure does not imply that no disk/OS state changed. |
| Destruction | Attempt close, set the stored descriptor/handle to its invalid value, release the C++ owner. | `Dead`; native close errors are not reported by the destructor. |

An admitted empty read or write completes its loop without a native transfer.
Reopening an already owned `NativeFile` returns `invalid_argument` and preserves
the original resource. Operations requiring a handle reject unopened ownership
with `closed`. Offset addition and conversion to the native offset type
are admitted by the [native I/O guards](native-io-admission.md) before
`pread`/`pwrite`; arbitrary caller-provided pointers must still name live spans.

`sync_parent(path)` is a stateless operation relative to this owner. Darwin opens
the containing directory, attempts `fsync`, retries `EINTR`, closes it and returns
`ok` or `err(io)`. Native success alone does not qualify directory-entry durability
under every device or power-loss condition.

- **MOD-VFS-01 [I]:** an admitted owned handle has one C++ close authority; copy
  ownership is disabled. A successful native lock is retained until handle release.
- **MOD-VFS-02 [I]:** transfer progress satisfies `0 <= completed <= span.size()`;
  success means the requested transfer loop completed, not power-loss durability.
- **MOD-VFS-03 [P]:** qualify offset representability, handle/close failures,
  Darwin locking and synchronization semantics, including macOS physical
  durability. Native syscall success alone does not discharge these obligations.

## SnapshotFile, main file and WAL

The following SnapshotFile tables describe the historical v1 backend and its
earlier **[I]** scope. The active implementation is now the
[incremental-page refinement](incremental-page-wal.md) with
[container v2](../storage-v2.md); its ordering and evidence supersede these v1
append/recovery transitions. No historical v1 proof or campaign is transferred.

**[I] Sources:** [API](../../../include/glifistore/storage/snapshot_file.hpp),
[implementation](../../../src/storage/snapshot_file.cpp),
[format contract](../storage-v1.md).

`Q` contains factory states `Opening`, `Initializing`, `Loading`, `Recovering`,
stable states `Ready`, `Poisoned`, terminal `Destroyed`, and the commit transients
listed below, plus failed factory result `NoHandle`. `Q0 = {Opening}`, before a
handle is returned. `D`
contains in-memory header `H`, owning snapshot `S`, main/WAL bytes, prepared
candidate `N` and native-I/O history. Modes fix format version 1, 16 KiB main
header slots, nonzero database identity, a 320 MiB payload bound and 1 GiB main-file
bound. Access to a returned object requires external serialization / its enclosing
single-writer authority; this class supplies no internal mutex.

### Opening and recovery

| Event / transient | Guard and action | Outcome / next state |
| --- | --- | --- |
| `open(path)` | Reject an empty path; acquire/open main file and exclusive lock. | Invalid path: `err(invalid_argument)`; native errors propagate. No returned handle on failure. |
| Newly created main | Generate a nonzero identity; write both generation-zero superblocks, synchronize main, then synchronize its parent directory. | Continue to WAL opening, or return the encountered error. Initialization is not rolled back on failure. |
| Existing main | Validate file bounds and both headers. Reject two invalid headers, conflicting identities, or equal-generation roots that disagree. Choose the valid higher generation, preferring the first on a valid tie. Validate its referenced extent and payload CRC. | Continue, or `err(corruption)` / a native error. A selected higher root with invalid payload is not automatically replaced by the older root. |
| WAL opening | Open `path + ".wal"`; if newly created, synchronize WAL and its parent directory. | Enter `Recovering`, or return an error. The main-file owner remains private to the factory. |
| WAL empty | No recovery record. | `Ready`. |
| `0 < WAL.size < 64` | Treat as incomplete; truncate and synchronize WAL. | `Ready` on success; return the encountered error otherwise. |
| WAL at least 64 bytes | Check bounded size, header magic/version/reserved bytes/checksum, payload length and database identity. | Invalid header/identity/size: `err(corruption)`; failed native read: its error. |
| Valid header, fewer bytes than header + payload + footer | Treat as incomplete; truncate and synchronize WAL. | `Ready` on success; return the encountered error otherwise. |
| Complete-sized WAL | Require exact size, valid commit footer and payload checksum. | Invalid/trailing data: `err(corruption)`; read/allocation errors follow their factory boundary. |
| Complete WAL generation equals `H.g` | Require its payload to equal the selected snapshot; rewrite both redundant header slots and synchronize main before retiring WAL. | Disagreement: `err(corruption)`; otherwise clear/synchronize WAL and enter `Ready`. |
| Complete WAL generation differs from `H.g` | Require `H.g < UINT64_MAX` and `WAL.g = H.g + 1`; publish the WAL payload to main, update the owning snapshot, clear/synchronize WAL. | Success: `Ready`; another generation: `err(corruption)`; I/O/limit failure returns its error. |

The factory maps caught `bad_alloc` to `limit` and another caught standard
exception to `io`. A failed open returns no usable object, but recovery or
initialization may already have changed files. It is not a transaction rollback.

### Read and commit

| Source / event | Guard and actions in code order | Outcome / target |
| --- | --- | --- |
| `Ready`, `read()` | Copy the owning snapshot. | `ok(copy) -> Ready`; caught allocation failure gives `err(limit)`. |
| `Poisoned`, `read()` or `commit(...)` | Health guard fails. | `err(indeterminate) -> Poisoned`; close and reopen are required. |
| `Ready`, `commit(payload, g')` | In order: check payload bound; require exactly `g' = H.g + 1` without generation exhaustion; query main size; check admitted main extent. | Bound failure: `err(limit)`; wrong/exhausted generation: `err(conflict)`; size query failure propagates. No WAL mutation has begun. |
| `Preparing` | Allocate/copy `N = Snapshot(g', payload)`; construct bounded WAL header and commit footer in memory. | Caught allocation failure before arming gives `err(limit) -> Ready`. |
| `WalWriting` | Set `poisoned = true` **before** WAL resize/write; truncate WAL, write header, payload and footer in that order. | Continue to `WalSynchronizing`; a returned failure becomes `err(indeterminate) -> Poisoned`. |
| `WalSynchronizing` | Synchronize WAL. | Continue to `MainPayload`; failure gives `err(indeterminate) -> Poisoned`. |
| `MainPayload` | Append payload at a 16 KiB-aligned main extent; ensure an empty payload's extent exists; synchronize main. | Continue to `RootFirst`; failure gives `err(indeterminate) -> Poisoned`. |
| `RootFirst`, then `RootSecond` | Write and synchronize the new header in slot `g' mod 2`, then write and synchronize the other slot; set private `H = H'` after both succeed. | Continue to `WalClearing`; failure gives `err(indeterminate) -> Poisoned`. |
| `WalClearing` | Truncate and synchronize WAL; move `N` into `S`; clear poison. | `ok -> Ready`. A failure before completion gives `err(indeterminate) -> Poisoned`. |
| Any stable state, destruction | Release main/WAL native owners; no retry or automatic recovery is performed here. | `Destroyed`. |

Caught allocation failure after the poison flag is armed maps to
`indeterminate`. In particular, header publication can finish before WAL clearing
fails: a poisoned object's private `H` may describe the new root while `S` still
holds the earlier snapshot. `read()` rejects that object, so `H.g = S.g` is a
**healthy-state** invariant rather than an unconditional invariant. The poisoned
object does not expose a retry transition that clears poison.

- **MOD-SNAP-01 [I]:** in `Ready`, `H` and `S` agree on generation and admitted
  payload; the selected format identity is nonzero and remains unchanged by commit.
- **MOD-SNAP-02 [I]:** success follows the ordered WAL/main/root/WAL-retirement
  sequence above. No successful acknowledgement is issued before that sequence
  completes; syscall ordering is not itself a qualified physical durability proof.
- **MOD-SNAP-03 [I]:** after arming, a reported commit failure is not presented as
  a known rollback, and the live handle rejects further read/commit operations.
- **MOD-SNAP-04 [P]:** discharge a crash/refinement model against explicit OS,
  filesystem and device assumptions, including every partial write/sync/close,
  allocation failure and redundant-root/WAL combination. No finite-state proof
  or complete fault matrix is claimed by these tables.

## Independent PageFile

**[I] Sources:** [API](../../../include/glifistore/storage/page_file.hpp),
[implementation](../../../src/storage/pager/page_file.cpp),
[pager contract](../pager-foundation.md). This pager is independent of the SQL
snapshot/WAL backend; mutable page writes are not transaction-WAL protected.

`Q = {Opening, BindingNamespace, Ready, Reading, WritingRecord, Synchronizing, PublishingMap, Poisoned, NoHandle, Destroyed}`;
`Q0 = {Opening}`.
`D = (generation, bitmap, allocated_count, records, file_bytes, native_history)`.
Modes fix `page_bytes in {4096,8192,16384,32768}` and `1 <= max_pages <= 65536`;
both requested settings must match an existing file. Two 16 KiB metadata slots
precede fixed-position records; page identifiers are in `1..max_pages`. Calls,
including those from different buffer pools sharing the file, require external
serialization.

Opening proceeds through `Opening`, checked file admission and
`BindingNamespace` before `Ready`. In the existing-file mode, an admitted map
does not certify that the directory entry was synchronized by the earlier
owner. [ADR 0026](../../adr/0026-pager-directory-admission.md) requires the
directory request in both creation and reopen modes. Failure gives no handle.
After a failed existing-file attempt the map bytes remain as read, and retry
can proceed after validating them again. No allocation or page write is exposed
until `Ready`.

For admitted payload size `p` and record ordinal `n`, define the exclusive
extent `E(n) = 32768 + n * (32 + p)`. Ordinal zero denotes the empty record
area. The maximum ordinal is at most 65,536, so the expression fits the
unsigned file extent and Darwin file offsets. Existing files first pass the
format-wide length guard. After selecting metadata and matching the requested
geometry, require `file_bytes <= E(max_pages)`, then
`file_bytes >= E(last_allocated)`. Both bounds include equality. Deallocation
may retain bytes beyond the last allocation and an interrupted initialization
may leave a partial free record. Both remain admissible inside this interval.
The upper check adds constant work and space and issues no additional I/O.
Reject before directory synchronization; reopen performs neither a truncation
nor a record write. See [ADR 0040](../../adr/0040-pager-file-extent.md).

| Event | Guard / actions | Outcome and stable state |
| --- | --- | --- |
| `open(path,p,max)` | Validate arguments, open and lock the native file. A new file gets two zero-allocation metadata copies and synchronization; an existing file validates the format-wide length and both metadata copies, chooses the higher valid generation, requires matching geometry and checks the selected extent bounds. Request directory synchronization on either admitted path. | `ok(owner) -> Ready`; invalid settings: `invalid_argument`; invalid encoding/extents: `corruption`; native errors propagate; caught allocation failure: `limit`. Records are not all checksum-validated at open. |
| `allocate()` | Require healthy state, free capacity and nonexhausted generation. Select the lowest free identifier and prepare the next bitmap. Write a zeroed record, synchronize data, then write and synchronize both next-generation metadata copies. Adopt metadata after both copies succeed. | `ok(id) -> Ready`; preflight exhaustion: `limit`; failure during the armed sequence: `indeterminate -> Poisoned`. |
| `deallocate(id)` | Require allocated id and nonexhausted generation. Caller must first invalidate every cached copy. Clear its bitmap bit, update count/generation, publish/synchronize both metadata copies. | `ok -> Ready`; invalid id: `invalid_argument`; generation exhaustion: `limit`; I/O publication failure: `indeterminate -> Poisoned`. Record bytes are not erased and file length is not reduced. |
| `read(id)` | Require allocated id. Read and validate record header/id/length/checksum/reserved fields, then payload and its CRC. | `ok(owned_bytes) -> Ready`; private payload allocation failure: `limit`; invalid id: `invalid_argument`. Native read failure or corruption sets poison and returns that first `io`/`corruption` error, or `indeterminate` if its diagnostic cannot allocate. |
| `read_into(id, destination)` | Require allocated id and a writable span of exactly `page_bytes`. Check the same header before transferring and validating the payload. | `ok -> Ready`; rejected arguments: `invalid_argument`; header failures leave the destination untouched. Payload failure can leave unverified bytes and poisons the file. See the [page-read model](page-read-staging.md). |
| `write(id, bytes)` | Require allocated id and exactly `page_bytes` bytes. Write record header, then payload. | `ok -> Ready`, without an implicit sync; invalid input: `invalid_argument`. Native write failure is mapped to `indeterminate -> Poisoned`, including a partially written record. |
| `sync()` | Require healthy state; call native synchronization. | `ok -> Ready`; failure: `indeterminate -> Poisoned`. |
| Data operations from `Poisoned` | Availability guard fails before ordinary validation. | `err(indeterminate) -> Poisoned`. Geometry/count accessors still report local metadata; they do not clear poison or certify disk state. |
| Destruction | Release the native owner. | `Destroyed`; no automatic repair or transactional rollback. |

For `allocate`, `deallocate`, `write` and `sync`, finish input admission and
prepare encoded bytes before arming the live owner's I/O failure state. Arm it
before the first write or synchronization and keep it armed until all I/O for
the call completes. Adopt allocation metadata only after both map copies
succeed. Successful completion restores `Ready`. A returned native failure or
a failure to allocate its diagnostic gives `indeterminate -> Poisoned`.
When diagnostic allocation fails, the error code can carry an empty message.
The health guard remains able to return `indeterminate` on later calls even
when diagnostic space is unavailable. See [ADR 0038](../../adr/0038-pager-mutation-failure-state.md).

**Pager admission and preparation failures [I].** The checked argument,
allocation-capacity and health guards retain their error code when diagnostic
storage is unavailable. A standard allocation failure while opening returns
`limit` with an empty message and no owner. The new-file mode can leave its
owned namespace entry according to the existing create contract. Preparation
failures during allocation and deallocation return `limit` with an empty
message and preserve the current allocation map. These outcomes use no
additional allocation, I/O or retry. Native witnesses must check the factory
and guard error codes and verify that an existing healthy owner retains its
page and allocation count. The existing first-error and poison rules after a
failed record read or armed mutation continue to apply.

- **MOD-PAGE-01 [I]:** admitted metadata satisfies
  `allocated_count = popcount(bitmap) <= max_pages`; zero and out-of-range
  identifiers are never members. In-memory metadata is replaced only after a
  successful redundant-map publication.
- **MOD-PAGE-02 [I]:** successful allocation sequences zero-record write and data
  synchronization before map publication. Successful `write()` alone is not a
  synchronization acknowledgement or an atomic multi-page transaction.
- **MOD-PAGE-03 [I]:** a reported uncertain I/O outcome poisons the live file
  for its remaining lifetime. The first read error's code and later availability
  errors can differ as specified above. The mutation failure state is armed
  while the caller has exclusive access and cleared only on success. Its
  allocation-failure transition requires no heap storage. Check that invalid
  arguments reject before native I/O. Inject diagnostic allocation failure
  after a completed write or synchronization, then check rejected access and
  unchanged in-memory allocation count.
- **MOD-PAGE-04 [P]:** model and qualify page reuse, crash selection of metadata,
  in-place record tearing and cache coherence before transaction integration.
  Reopen selects valid metadata; it does not replay a page WAL or guarantee
  recovery of the last mutable record write.

## BufferPool and PagePin

**[I] Sources:** [APIs](../../../include/glifistore/storage/buffer_pool.hpp),
[implementation](../../../src/storage/buffer/buffer_pool.cpp).

For shared pool state, `Q = {Constructing, Ready, Loading, WritingBack, Flushing,
Poisoned, NoHandle, Destroyed}` and `Q0 = {Constructing}`. `D` contains a fixed
frame array, one private staging vector, recency clock and shared `PageFile`.
Each frame has `(id, payload, last_use, pins, dirty)`; `id = 0` means no cached
page. Orthogonal modes are frame occupancy, `pins = 0` versus `pins > 0`, dirty
mark, and owner mode `{pool_and_optional_pins, pins_only, no_owners}`. Destruction
of the pool handle does not imply destruction of state retained by pins.

For a pool handle, `Q_pool = {Active, Vacant}` with a successful factory
returning an `Active` handle. Active handles share the underlying pool state.
Vacant handles have no state and can be copied, assigned or destroyed. Access
through a handle requires the handle object itself to remain live and stable
through the call. Serialize assignments and destruction of that handle
externally. The shared state still serializes its metadata across distinct
active handles.

Metadata operations take the pool mutex. Returned byte spans are **not** protected
by a mutex throughout their use: data access through every pin to the same page
must be externally serialized. Direct writes/deallocation and another pool's
cache require explicit coherence/invalidation discipline.
Pool health and underlying `PageFile` health are distinct variables. Creation and
a cached hit do not query the file's availability; an error is propagated to pool
health when a relevant file operation actually runs.

| Event | Guard / actions | Outcome / state |
| --- | --- | --- |
| `create(file, capacity)` | Require a file, positive capacity and at most 64 MiB of frame payload budget; allocate fixed frame descriptors. | `ok(pool) -> Ready`; invalid bounds: `invalid_argument`; caught allocation failure: `limit`. One page of load staging can exist in addition to cached payloads. |
| `pin(id)`, cached hit | Require healthy state, in-range id and nonexhausted clock/pin counter. Increment that frame's pin count and recency clock; return a move-only pin. | `ok(pin) -> Ready`. A hit does not re-read the file or revalidate its allocation bitmap. |
| `pin(id)`, cache miss | Require an unpinned frame; select the least-recently-used candidate, choosing the first on equal recency. Load and verify the replacement in private staging. Write a dirty victim through `PageFile::write`, then exchange buffers and install its replacement. | `ok(pin) -> Ready`; all frames pinned: `busy`; bounds/counter errors: `invalid_argument`/`limit`. The old frame and dirty mark stay in place if staging or writeback fails. A file `io`, `corruption` or `indeterminate` error poisons the pool. |
| Failed miss after starting writeback | The requested page is already verified. A dirty victim write can fail after modifying some on-disk bytes. | Preserve the old cached frame and its dirty mark. A failed pending-page read never reaches this writeback phase. See the [page-read model](page-read-staging.md). |
| `flush()` | Require healthy state and **all** pin counts zero. Write dirty frames in frame order, clearing each mark after its successful write; then call `PageFile::sync`, even if no frame was dirty. | `ok -> Ready`; a pin gives `busy` before writeback. I/O-class failure poisons the pool; prior frame writes/mark changes are not rolled back. |
| `invalidate(id)` | Require healthy state. If cached and pinned, reject; if cached and unpinned, set `id=0`, `dirty=false`, `last_use=0`. Otherwise do nothing. | `ok` or `busy`; dirty bytes can be deliberately discarded without writeback. Payload capacity/old bytes need not be erased. Uncached identifiers are accepted as a no-op. |
| Service operation from `Poisoned` | Availability guard fails. | `err(indeterminate)`; recreate the pool after resolving the file state. |
| Pool-handle copy or copy assignment | Share the source's state if active, or copy its vacancy. Release any replaced handle's state owner. | The source and all active pins retain their ownership. Assignment can restore an active handle from a vacant one. |
| Pool-handle move construction or assignment | A distinct destination transfers the source's state, or its vacancy. Release any replaced handle's state owner. | The source becomes `Vacant`. Self move assignment preserves the original state. No pin count changes. |
| `pin()`, `flush()`, `invalidate()` on a vacant handle | Reject before locking, argument validation or file access. | `err(closed) -> Vacant`. |
| `capacity()` | An active handle reads the immutable frame count. A vacant handle observes zero. | Handle and shared state stay unchanged. |
| Pool-handle destruction | Release its shared-state owner; do not flush. | If pins remain, enter `pins_only` owner mode; after the last state owner is released, `Destroyed`. Dirty data is not silently synchronized. |

Pool admission, allocation and health checks choose their error code before
constructing diagnostic text. If that optional text cannot allocate, return
the same error code with an empty message and the same successor state.
Forward a diagnostic received from the pager by ownership transfer. A failure
already returned by the pager must stay visible after any pool poison transition,
including when no allocation can succeed. These rules apply to both metadata
modes and use constant additional work and space without I/O.

For a `PagePin`, `Q_pin = {Active, Released}` and `D_pin = (shared_state, frame)`.
`Q0_pin = {Active}`: no public empty constructor exists, and only a successful
`pin` creates that initial active ownership.

| Pin event | Transition and observation |
| --- | --- |
| Move construction | Transfer state/frame to the destination without incrementing frame pins; source becomes `Released`. |
| Move assignment | Except self-assignment, release the destination's old active pin, then transfer the source's ownership; source becomes `Released`. |
| `bytes()` | Active: return a borrowed const span. Released: return an empty span. This is not an `Expected` failure path. |
| `mutable_bytes()` | Active: under the metadata mutex set `dirty=true`, then return a borrowed mutable span. Released: return an empty span. The mutex does not cover subsequent caller writes. |
| Destruction / private release | Active: decrement its frame's pins once under the mutex and release shared ownership; transition to `Released`. No writeback is performed. |

- **MOD-BUF-01 [I]:** under the admission/lifetime protocol, frame pin counts
  equal active pin owners and a frame with `pins > 0` is not selected for eviction
  or invalidation. Each move transfers one pin authority rather than copying it.
- **MOD-BUF-02 [I]:** a span requires its associated pin authority to remain
  owned; a valid move transfers that lifetime anchor with the pin. Keeping the
  pool handle alive does not extend a released pin's borrow contract. A pin
  can retain state after pool-handle destruction, but cannot flush it by itself.
- **MOD-BUF-03 [I]:** `dirty=false` means no currently marked cached writeback,
  **not** that this frame's bytes have been synchronized. Dirty eviction does not
  call `sync`; a successful explicit `flush` supplies the synchronization sequence.
- **MOD-BUF-05:** handle admission adds constant work and no storage or I/O on
  the active path. Vacant rejection cannot lock the cache or touch the former
  state. Handle copies and moves retain the existing shared-owner bounds.
  Final-owner release keeps its ordinary reclamation cost in the number of
  frames and owned payloads. Verify move construction and assignment, closed
  rejection precedence, reassignment, self move, shared visibility and lock
  lifetime while the last owner is an active pin.
- **MOD-BUF-04 [P]:** qualify replacement/writeback failures and the external
  file/cache/alias discipline, including different pools, page reuse and all
  destruction orders. Native mutex failures and exhaustive allocation failures
  are not proved impossible by `noexcept` pin release.

## Arena

**[I] Sources:** [API](../../../include/glifistore/memory/arena.hpp),
[implementation](../../../src/memory/arena.cpp).

`Q = {Constructing, Ready, Allocating, NoHandle, Destroyed}` and `Q0 = {Constructing}`;
`D = (capacity, used, high_water, outstanding_borrows)`. Modes are fixed budget
and thread confinement. `outstanding_borrows` is a specification variable for
client lifetime obligations, not a runtime ownership registry.

| Event | Guard and transition |
| --- | --- |
| Construct with capacity `C` | Allocate the backing byte vector; on success enter `Ready` with `used=high_water=0`. Standard allocation exceptions can escape construction. |
| Allocate `(n,a)` | Require power-of-two nonzero alignment and available aligned space. Reserve `max(n,1)` bytes plus alignment padding; advance `used`, update `high_water=max(high_water,used)`, return the aligned borrow and reenter `Ready`. |
| Allocation rejection | Invalid alignment, full budget or no fitting aligned extent throws `std::bad_alloc`; counters remain unchanged. This is the required PMR allocation exception channel, not `Result`. |
| Deallocate | No operation on counters or backing storage; individual space is not reclaimed. |
| `reset()` | Client precondition: all allocations/borrows are dead. Set `used=0`; retain `high_water` and capacity. No object destructors are run and no borrow liveness is checked. |
| Destruction | Client precondition: no remaining use of allocations. Release backing storage. |

- **MOD-ARENA-01 [I]:** `0 <= used <= high_water <= capacity`; high-water usage
  never decreases, including across resets. A zero-byte request consumes at
  least one byte on success.
- **MOD-ARENA-02 [I]:** no allocation falls back to an upstream memory resource;
  resource equality is identity equality. The arena is not internally thread-safe.
- **MOD-ARENA-03 [P]:** verify client object destruction/borrow discipline and
  resource exhaustion boundaries; a reset cannot establish those properties itself.

## Checked codecs and CRC32C

**[I] Source:** [codec helpers](../../../include/glifistore/core/codec.hpp).

Checked arithmetic and one-shot codecs are stateless transducers with `Q = Q0 = {Ready}`; `D` is
the admitted input/output span and typed operands. The `UnsignedInteger` concept
admits unqualified unsigned integral value types other than `bool`. Explicit
cv-qualified template arguments are rejected before substitution into the helpers.
Ordinary by-value deduction still accepts values read from const and volatile
objects. Spans must remain live and caller access must avoid data races. A span
length does not prove owner lifetime.

| Event | Guard / result / effect |
| --- | --- |
| `checked_add<T>(a,b)` | `b <= max(T)-a`: `ok(a+b)`; otherwise `err(limit)`. |
| `checked_multiply<T>(a,b)` | `a=0` or `b <= max(T)/a`: `ok(a*b)`; otherwise `err(limit)`. |
| `read_le<T>(bytes,o)` | `o <= size` and `size-o >= sizeof(T)`: decode exactly that little-endian extent; otherwise `err(corruption)` with the requested offset. No input mutation. |
| `write_le<T>(bytes,o,v)` | Same extent guard: encode little-endian bytes; otherwise `err(limit)` with the requested offset. The guard precedes mutation, so an extent rejection leaves output bytes unchanged. |
| `crc32c(bytes)` | Return the portable Castagnoli checksum without changing input; no error variant. |

- **MOD-CODEC-01 [I]:** admitted integer encoding is explicit little-endian and
  independent of the C++ object's memory representation; rejected arithmetic is
  not evaluated as overflowing arithmetic.
- **MOD-CODEC-02 [I]:** CRC32C is deterministic, but distinct byte strings can
  share a checksum. A matching CRC is not authentication or proof that arbitrary
  bytes encode a valid object.
- **MOD-CODEC-03 [P]:** independently verify all widths/offsets and upper-layer
  admission invariants. A helper's checked extent does not validate every private
  storage helper or native offset conversion elsewhere in the implementation.

Checked addition and multiplication have a constant-evaluation route with
the same range guard and result category. The guard keeps a successful narrow
operation representable after the integer promotions. Each operation takes
constant time and auxiliary space for the admitted native integer widths.
Success constructs only the typed value. Rejection owns the existing
diagnostic string, whose construction may allocate. The C++23 error policy
governs allocation failures at the enclosing operation boundary.

### Codec refactoring contract, specified before implementation [I]

The wire format, CRC parameters and persistence call order remain unchanged.
The checksum helpers use one portable, compile-time
256-entry Castagnoli transition table. An incremental `Crc32c` value has control
state `Accumulating` and data state `s`, initially `0xffffffff`. Feeding a byte
applies the reflected eight-bit transition to `s`; feeding `n` zero bytes applies
that same transition `n` times. Reading the checksum returns `~s` without changing
`s`; subsequent updates remain admitted. Copying copies only the checksum state.

`crc32c(bytes)` must equal the existing initial/final-XOR checksum byte for byte.
The new checked `crc32c_zeroed(bytes, offset, count)` first requires
`offset <= size && count <= size-offset`; an invalid range returns
`invalid_argument` without scanning or mutating input. Success processes the
prefix, a same-length logical zero range and the suffix through the one
incremental transition function. No copy of the input is required. Zero length is
admitted, including `offset == size`; no checksum collision/authenticity claim changes.

Fixed-extent little-endian overloads admit exactly `sizeof(T)` bytes for unsigned
`T` and are infallible under the ordinary live-span precondition. Existing dynamic
`read_le`/`write_le` retain their `Expected` guards and error classes before
delegating to those fixed-extent operations. Private snapshot helpers encode the
field type and offset in template parameters and require the field to fit its
array at compilation. They must not silently narrow a runtime value or accept a
runtime width. Constant 32-bit fields are explicitly typed; variable 64-bit fields
remain 64-bit. Snapshot/WAL checksum validation uses the shared zero-field helper.

Required witnesses are the Castagnoli check vector, an independently written
bit-at-a-time reference over bounded deterministic data, split/zero-field
equivalence, empty/end/overflow range cases and every supported integer width.
Existing storage format/recovery cases must continue to read and emit compatible
bytes. These witnesses do not establish hardware acceleration or physical durability.

### Incremental storage CRC for ordered redo

The private storage accumulator refines the same `Accumulating` state and
initial and final XOR. Each update borrows one live byte span and advances the
remainder for its exact length. Empty updates preserve the state. Intermediate
checksums are reads and leave the accumulator available for later updates. The
caller owns the accumulator and serializes mutation. There is no allocation or
retained borrowed storage. The v3 writer and scanner feed the complete stored
header followed by each complete frame in order. The footer is outside this
checksum domain. This preserves previously written WAL bytes and error outcomes.

Compile-time selection follows the existing storage CRC32C adapter. A
little-endian macOS arm64 build with the compiler CRC feature consumes complete 64-bit
chunks and byte tails. The portable mode uses the same byte transition table as
the reference accumulator. Both modes must match an independent oracle over
prefix checkpoints, unaligned spans, arbitrary splits, and real v3 WAL records.
Native timing compares the selected and portable incremental checksum over the
same ordered record bytes and reports elapsed checksum time separately from I/O.

## Immutable scalar values

**[I] Sources:** [scalar APIs](../../../include/glifistore/scalars.hpp),
[implementation](../../../src/types/scalars.cpp),
[scalar contract](../scalars-v1.md).

For each scalar, `Q = {Constructing, Valid, Formatting, Rejected, Destroyed}` and
`Q0 = {Constructing}`. A successful constructor
or factory produces a value satisfying its representation invariant; a failed
factory returns no new value and does not mutate an existing value. Modes are
representation parameters, not mutable runtime placement modes. Formatting owns
its returned string and can allocate; it is not a `noexcept`/`Expected` operation.
Ordinary scalar copy/move/assignment transfers an admitted value and preserves
the representation invariant; it is not a parser or range-admission event.
Destruction ends the scalar value's lifetime in `Destroyed`; it does not change
other independent scalar copies or owning strings previously returned by formatting.

| Type and data invariant | Admitted events and outcomes |
| --- | --- |
| `Decimal(c,s)`: `abs(c) <= 999999999999999999`, `0 <= s <= 18`; mathematical value `c * 10^(-s)`. Default `(0,0)`. | `from_parts` rejects out-of-range parts with `limit`. `parse` requires 1..64 bytes, optional sign, integer digits and optional nonempty fraction; malformed text is `invalid_argument`, coefficient/scale overflow is `limit`. It preserves scale; sign of zero is not stored. `to_string` emits that exact decimal representation. Comparison/equality use exact numeric value, so equal values with different scales compare equal. |
| `Date(d)`: proleptic Gregorian day in years 0001..9999. Default day is the Unix epoch. | `from_days` rejects range overflow with `limit`; `parse` requires valid `YYYY-MM-DD`, otherwise `invalid_argument`. Formatting emits that date. No timezone or locale is applied. |
| `Timestamp(u)`: UTC microseconds from 0001-01-01T00:00:00 through 9999-12-31T23:59:59.999999. Default is the Unix epoch. | `from_microseconds` rejects range overflow with `limit`. Parsing requires valid date/time, `T` or space separator, optional 1..6 fractional digits and optional uppercase `Z`; absent zone means UTC. Invalid syntax/time is `invalid_argument`; leap second `60`, `24:00` and numeric zone offsets are not accepted. Formatting emits `T`, trailing `Z` and six fractional digits when the fraction is nonzero. |

The DECIMAL digit transition validates the digit before accumulation. Its
coefficient ceiling is `10 * floor(ceiling / 10) + 9`. For every admitted digit
the previous coefficient must be at most `floor(ceiling / 10)`. This guard
preserves the overflow result and its precedence before the scale check.
Review with exact last-digit boundary cases and matched native parser workloads.

- **MOD-SCALAR-01 [I]:** scalar data remains in its admitted domain after public
  construction; accessors/comparisons do not mutate it. Parsing is a constrained
  scalar API, not proof of all SQL:2023 lexical or semantic requirements.
- **MOD-SCALAR-02 [P]:** demonstrate independent semantic oracles, exceptional
  resource behavior and integration with SQL types. These standalone scalar
  classes do not establish runtime DECIMAL/DATE/TIMESTAMP SQL support by themselves.

### Exact Decimal comparison by scale

Status [I] refinement for two `Valid` Decimal operands. Equal scales
compare the signed coefficients directly. For a coarser coefficient `c`, finer
coefficient `f` and positive `d = 10^(fine_scale - coarse_scale)`, write
`f = d*q + r` using truncation toward zero. If `c` differs from `q`, their
ordering is decisive because `abs(r) < d`. If `c = q`, compare zero with the
signed remainder. Reverse the order when the finer operand is on the left.

The scale difference is in `1..18` on the unequal-scale path, so the table
of powers and both signed operands fit 64 bits. The divisor is positive and
the quotient and remainder cannot overflow. No ownership, representation,
construction or formatting transition changes. Comparison returns its exact
ordering without allocation or formatting. Verify all scale pairs against a
decimal-digit oracle, including signed values, zero, ties and an adjacent
remainder. Native paired timings cover same-scale, mixed-scale and tied inputs.

## Non-owning column and selection views

**[I] Source:** [vector views](../../../include/glifistore/vector.hpp).
`Q = {Bound, Expired, Destroyed}`; `Bound` requires valid external owners, and their invalidation
can lead to specification state `Expired`. Destruction of a view
releases no owned values. `D` is spans plus the requested index/row bound.
`Q0 = {Bound}` under the live-owner binding precondition.
`Expired` describes invalid caller usage, not a checked implementation state with
an `Expected` recovery transition. No view-access event is admitted from it.
Owner invalidation transitions `Bound -> Expired`; view destruction transitions
either nonterminal state to `Destroyed`, without destroying the referred-to data.

| View / mode | Event and relation |
| --- | --- |
| `ColumnVector<T>` with empty validity span (`AllValid`) | `valid(i)` first requires `i < values.size()`, then returns `ok(true)`. Out-of-range is `invalid_argument`, even in this mode. |
| `ColumnVector<T>` with nonempty validity span (`Bitmap`) | After the value-index guard, require `i/64 < validity.size()`; return the selected bit. A missing word returns `invalid_argument`. This checks the requested index, not the bitmap's adequacy for every other value. |
| `SelectionVector` | `validate(row_count)` scans all indices and returns `ok` iff every index is below `row_count`; otherwise `invalid_argument`. Empty selection succeeds, including for zero rows. Ordering and duplicate indices are permitted and unchanged. |

- **MOD-VIEW-01 [I]:** views do not extend owner lifetime or prevent mutation
  through another alias. Value/bitmap/selection storage must outlive each access;
  caller synchronization is required for conflicting access.
- **MOD-VIEW-02 [P]:** verify every producer/consumer's ownership and shape
  relationship before using these views as a vectorized execution contract. The
  current view checks do not implement SIMD, a vectorized query engine or automatic
  placement.

## Evidence and remaining proof obligations

**[I]** Relevant executable witnesses are the
[storage](../../../tests/storage_tests.cpp),
[page/pool](../../../tests/page_tests.cpp),
[Foundation](../../../tests/foundation_tests.cpp),
[scalar](../../../tests/scalar_tests.cpp) and
[bounded property](../../../tests/property_tests.cpp) suites. Their actual campaigns
and limits belong to [traceability](../../../engineering/project.json), not to an
assumption that every relation above has been exhaustively exercised.

**[P]** A complete verification effort must connect concrete control/data states
to these abstractions, enumerate environment assumptions, identify every supported
transition/outcome pair, and discharge refinement, safety and progress obligations
with recorded evidence. Crash consistency needs a persistence model distinct from
C++ happens-before; poison/admission handling needs failure injection, and borrow
safety needs client as well as component reasoning. These descriptive models do
not supply certification, finite exhaustive coverage, a complete allocation-fault
campaign or a qualified native durability contract.
