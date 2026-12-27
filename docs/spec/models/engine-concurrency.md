# Engine, ownership and concurrency models

This document specifies an implementation-derived baseline **[I]** for the current
engine. It separates observable control states, internal transition phases and
orthogonal operating modes. Requirements marked **[P]** describe proposed future
work and are not implemented features. Neither this description nor the cited
tests constitute a machine-checked refinement proof, exhaustive interleaving
analysis, serializability proof or durability qualification.

The authoritative implementation is
[database.cpp](../../../src/core/database.cpp),
[state.hpp](../../../src/core/state.hpp),
[executor.cpp](../../../src/execution/executor.cpp),
[immutable_publication.hpp](../../../include/glifistore/concurrency/immutable_publication.hpp),
[spsc_queue.hpp](../../../include/glifistore/concurrency/spsc_queue.hpp) and
[parallel_executor.cpp](../../../src/concurrency/parallel_executor.cpp).
Existing contracts remain in [client semantics](../client-semantics-v1.md) and
[concurrency v1](../concurrency-v1.md). Persistent commit/recovery is delegated to
the storage component; a memory-publication event is not a disk-durability event.

## 1. Notation and semantic boundary

For a component `c`, use the guarded labelled transition system

`M_c = (Q_c, D_c, Sigma_c, ->_c, Q0_c, Inv_c, Out_c)`.

`Q_c` is the finite control-state set; `D_c` contains data and ownership variables;
`Sigma_c` contains operation, environment and internal events; `Q0_c` is the
initial control-state set; `Inv_c` contains required safety predicates; and
`Out_c` contains observable results. A transition is written

`(q, d, m) -- event [guard] / action ; output --> (q', d', m')`.

`m` is an orthogonal mode vector. Modes do not create additional named control
states unless they change the transition relation. The system is a relation,
not a total deterministic function: scheduler choices, admissible atomic
observations, concurrent commits, allocation and I/O outcomes are inputs to it.
Finite `Q_c` does not imply a small or finitely enumerated global model.

`ok(v)` means a successful checked `Result<T>`; `err(code)` means
`std::unexpected(Error{...})`. Messages and offsets accompany the error where the
implementation supplies them. A failed guard is not automatically a recoverable
error. C++ constraints reject some operations at compilation, and lifetime,
thread-confinement or exclusive-publisher violations are outside the supported
transition relation. They must not be modelled as an invented `ErrorCode`.

Each table below describes the normal checked-result relation. Standard allocation,
error-string construction and some standard-library operations can still throw.
Those exceptional exits are a residual boundary, not implicit successful rollback
or a claim that every public call is `noexcept`. A transition with no output is
internal. Ghost variables such as a terminal reason or completed-index set aid
reasoning; they are not additional implementation fields.

For a checked rejection in the database, parameter binding, immutable
publication or executor, the operation selects the error code first. Where
the operation admits an optional static diagnostic, a shared constructor
copies its text. If that allocation fails, it returns the same code and an
empty message. The offset is zero for these diagnostics. The caller owns
rollback, slot release and worker acknowledgment, with timing set by each
rejection transition.

## 2. Database handle and shared database authority [I]

### State, data and modes

The handle model has `Q_H = {Opening, Bound, Empty, NoHandle, Destroyed}` and
`Q0_H = {Opening}` for an `open` invocation. `NoHandle` is the failed factory
outcome, not a usable C++ object. `Empty` is a valid moved-from handle.
`owner` is either a shared `DatabaseState` identity or none.

The shared authority has
`Q_D = {Initializing, Healthy, Poisoned, Destroyed}` and starts in `Initializing`.
Its abstract data are current committed catalog `C_g`, generation `g`, strong
owners, optional V3 paged file, durable writer mutex, shared/exclusive commit mutex, bounded
SELECT cache lanes, executor-creation mutex, optional
executor and atomic health flag `p`. `Healthy` has `p = false`; `Poisoned` has
`p = true`. Once set, `p` is never cleared in that authority instance.

Orthogonal modes are:

| Mode | Domain and binding time | Meaning |
| --- | --- | --- |
| Persistence | `Memory` or `File`, fixed by `open` | Exact path `:memory:` selects an independent memory database; other nonempty paths delegate to V3 storage |
| Requested participants | `0..16`, fixed by options | Zero is an initial selection policy, not a dynamic workload controller |
| Resolved participants `w` | `1..16`, fixed after open | Zero resolves to `clamp(hardware_concurrency(), 1, 8)`; explicit `1..16` is retained; file handles admit up to `w` independent SELECT lanes |
| Executor presence | Absent or owned executor | Created lazily for eligible consolidation, SELECT work or private write preparation |
| Batch schedules | Independent flags and positive thresholds, fixed by `open` | Eligible SELECT, bulk writes and consolidation share one executor and transaction authority. |

The `.gsdb` suffix is a filename convention, not a state discriminator or a
substitute for storage-format validation.

### Handle and authority transitions

| Source/event | Guard | Action and output | Destination |
| --- | --- | --- | --- |
| `Opening / open` | Empty path, requested participants greater than 16, or a zero parallel threshold | Return `err(invalid_argument)` and no handle | `NoHandle` |
| `Opening / native capability check` | Publication or health metadata atomics fail the required native lock-free check | Return `err(unsupported)` | `NoHandle` |
| `Opening / load` | File mode | Open/read storage, decode nonempty catalog and match catalog/storage generations; propagate storage/decode error, or `corruption` for a mismatch/missing nonzero-generation payload | Continue initialization, or `NoHandle` |
| `Opening / initial publication` | Valid initial catalog and checked prepared node | Publish the initial catalog, retain authority and return `ok(Database)` | `Bound`, authority `Healthy` |
| `Opening / allocation failure` | Initialization throws `std::bad_alloc` before returning a handle | Unwind local owners and return `err(limit)` with no allocated diagnostic | `NoHandle` |
| `Bound` or `Empty / move` | Neither source nor destination handle is concurrently used | Transfer its shared owner if present; move assignment releases the destination's former owner | Source `Empty`; destination `Bound` iff an owner was transferred, otherwise `Empty` |
| `Empty / begin, query, execute, consolidate` | Core span-taking API path | `begin_transaction` returns `err(closed)`; wrappers propagate it | `Empty` |
| `Bound` or `Empty / destroy` | No concurrent use of that handle | Release this handle's strong owner if present | Handle `Destroyed`; authority may remain alive |
| Authority `/ indeterminate own commit` | Storage returns `indeterminate` | Release-store `p = true` before releasing the committing transaction's private owners | `Poisoned` |
| Authority `/ last owner release` | All authority operations are quiescent | Destroy executor, publication and file ownership according to their contracts | `Destroyed` |

Open failure does not imply that no filesystem effect occurred: the delegated
storage open can create or recover a file before a later initialization error.
Destroying a handle does not forcibly close transactions retaining the same
authority. Reopen of a file can therefore require releasing those old owners as
well as the handle, particularly after poison.

### Observation and safety predicates

- **DB-INV-1:** one authority serializes generation comparison, persistence and
  publication with `commit_mutex`; executor creation has a separate mutex.
- **DB-INV-2:** a published `C_g` is immutable; no public reader sees a private
  candidate before successful publication.
- **DB-INV-3:** observing `p = true` at a health check produces `indeterminate`.
  The code remains `indeterminate` if allocating its diagnostic fails.
  Already running operations are not retroactively cancelled. Acquire/release
  observations must be justified under the C++ memory model, not a wall-clock
  assumption that every load observes the latest store.
- **DB-INV-4:** a strong transaction owner can outlive the originating handle;
  destruction of the authority cannot overlap its operations.

`begin_transaction` checks health, attempts a bounded immutable pin, checks health
again and only then installs transaction owners. Its successful snapshot
observation is the validated publication read defined in section 4. An intervening
writer may publish another generation before `begin_transaction` returns; the
returned generation remains a valid earlier committed snapshot. This is not a
guarantee of reading the latest generation at return time.

If transaction-context allocation fails after pinning, release the temporary
pin and return `limit` without creating a transaction. A direct database query
unwinds its temporary syntax, result and snapshot owners if an allocation
throws during admission or evaluation. Query workers must acknowledge completion
before their borrowed objects can unwind. Memory exhaustion at these boundaries
uses an empty message so the error path does not need another allocation.

An admitted rejection selects its outcome before constructing optional text.
Invalid open options, unavailable native metadata, a malformed recovered
catalog publication, a moved-from database, an inactive transaction and a
valid non-SELECT passed to `query` keep their selected code if that text
cannot allocate. The open path transfers failures from storage and decoding
as owning values to keep the existing code, message and offset. These paths
use constant additional state and perform no additional lookup, publication
or I/O. Verify moved-from and inactive handles, competing invalid options,
and a non-SELECT admitted from a retained parser entry under exhaustion.

## 3. Transaction and commit protocol [I]

### State abstraction

`Q_T = {ActiveRead, ActiveWrite, Inactive, Destroyed}`.
After successful begin, `Q0_T = {ActiveRead}`. The handle uniquely owns its
active context. Construction supplies the authority owner `D` and pinned
snapshot `S` together and keeps both fixed for the context's lifetime. The
context optionally owns the private mutable candidate `W`. Stable states satisfy:

| State | Representation predicate |
| --- | --- |
| `ActiveRead` | Handle owns the context with `D` and `S`; `W` is absent |
| `ActiveWrite` | Handle owns the context with `D`, `S` and `W` |
| `Inactive` | Handle has released or transferred its context |
| `Destroyed` | C++ object lifetime ended; no operations are permitted |

`ActiveRead` means no private working catalog exists. It is not a semantic claim
that all previous SQL statements were read-only: a successful DML statement with
zero affected rows still installs `W` and becomes `ActiveWrite`.
Successful commit, terminal conflict, indeterminate persistence, explicit
rollback and move-from all have the same inactive representation. Their
different transition outcomes remain part of the observable history.
Moving an inactive handle transfers an absent context. Move assignment also
releases any active context previously owned by the destination.

For an active transaction, its visible catalog is `V = W` if present, otherwise
`V = S`. The transaction is confined to one thread, including prepare/commit.

### Statement and lifecycle transitions

| Event | Guard | Action and output | Stable destination |
| --- | --- | --- | --- |
| `query` or `execute` | `Inactive` | Core evaluation returns `err(closed)` | Unchanged |
| Evaluation health check | Active, observes poisoned authority | Return `err(indeterminate)`; retain transaction owners | Same active state |
| Parse/bind/validate | Active; parse, unsupported feature, argument, constraint or budget error | Return the supplied error; do not install a candidate | Same active state and prior SQL-visible data |
| Evaluation allocation failure | Active; an allocation throws during statement admission, reads or private mutation preparation | Unwind temporary owners and return `err(limit)` without allocating a diagnostic | Same active state and prior SQL-visible data |
| `query(non-SELECT)` | Statement parses successfully | Return `err(invalid_argument)` | Unchanged |
| `SELECT` through either method | Active, checks succeed | Evaluate `V` as const; return an owning result without creating `W` | Same active state |
| Successful ordinary DML | Active | Clone `V` into a private statement candidate, validate the statement and encoded catalog, and install it as `W` | `ActiveWrite` |
| Accepted INSERT continuation | ActiveWrite with validated `W` | Prepare detached rows, check the appended extent and publish the rows into the private candidate as defined by the [append model](transaction-append.md) | `ActiveWrite` |
| `rollback` | Any live transaction state | Reset context and release its owners; no compensating storage write | `Inactive` |
| Move | No concurrent use of either transaction | Transfer context, releasing the target's former context on assignment | Source `Inactive`; target retains transferred state |
| Destruction | Thread-confined/quiescent use | Release context; unfinished private changes are discarded | `Destroyed` |

The first two evaluation guards precede parsing on the core span-taking methods.
Variadic `execute` adapters bind parameters before entering those methods; a
binding error can consequently precede `closed` or poison checking. There is no
universal error-priority rule across different overloads. Internal statement
candidates can be partially modified and then discarded; the atomicity property
concerns the installed transaction state, not every temporary object.

Allocation failure before the observation is recorded leaves the read set
unchanged. One recorded before a later failure can remain as a conservative
dependency. A reused append candidate must unwind its staged suffix and remove
any newly inserted write dependency on allocation failure, as specified by the
[append model](transaction-append.md). The boundary does not include commit or
reinterpret the outcome of persistence I/O. Verify a rejected statement after a
previous write, its eventual commit, and a successful retry after the injected
failure is cleared. The added guards use constant auxiliary space and keep the
ordinary operation's allocation and traversal bounds.

The scalar adapter begins in `Binding` with a private vector and borrowed call
arguments. For an integral argument other than `bool`, signedness and the number
of value bits determine whether its entire type range fits BIGINT. Compare in
the argument type only when a bound can be exceeded, then narrow the admitted
value. This includes numeric character types admitted by `std::integral`. An
out-of-range argument yields `invalid_argument` and discards the private vector
before executing the statement. A `bool` keeps the BOOLEAN alternative. In
`Bound`, the span-taking operation borrows the completed vector through its
synchronous call. `Binding` and rejection leave the transaction's existing
private writes and observations intact. Native regressions must instantiate both
public adapters and check values around the signed and unsigned BIGINT bounds.

TEXT bindings refine the same `Binding` transition. The scalar adapter gives a
value implicitly convertible to `string_view` the TEXT interpretation, even when
the value has another implicit scalar conversion. Actual character pointers keep
the bounded C-string scan, including the null-pointer case. A character array
retains its extent `N` in the adapter. Inspect at most the lesser of `N` and the
TEXT byte limit plus one. If a terminator is present, bind the preceding bytes.
A missing terminator yields `invalid_argument` when the entire array fits the
byte limit, and `limit` when the scanned prefix exceeds it. Neither rejection
begins SQL evaluation. An owned
string rvalue may transfer its buffer after size admission. A string lvalue or
text view checks the byte limit before copying and preserves embedded zero bytes.
Verify both public adapters with overlapping conversions, fixed character arrays,
raw pointers, an exact-limit terminator and a missing terminator. An explicit
view can bind the full extent of an array, including embedded zero bytes.

The `Binding` state owns the temporary vector and evaluates user conversions on
the caller thread. If a conversion or allocation raises `std::bad_alloc`,
discard the vector and return `limit`. Any other exception from conversion
returns `execution`. In either case no database evaluation starts and there
is no change to the transaction's observations or private writes. Transfers
from earlier rvalue arguments may already have taken effect. The adapter tries
to attach the diagnostic after choosing the error code. If that optional text
allocation fails, return the chosen code with an empty diagnostic. This also
applies to diagnostic text for a TEXT extent, missing array terminator, or
BIGINT range rejected by the adapter. No transition
retries binding or re-invokes a user conversion. Verify both public adapters
with throwing view conversions, including an exhausted diagnostic allocation,
and check that private and published data retain their exact values.

A single `Value` lvalue already owns the exact cell representation. The typed
adapter can enter the span-taking operation directly with a one-cell span over
that lvalue. The caller retains the value and keeps it unchanged through the
synchronous call. The normal health, syntax and statement guards still run in
their existing order, including rejection of an oversized or valueless cell
where the statement validates parameters. The adapter needs constant auxiliary
space and no allocation for that call shape, independent of the TEXT length.
Verify both public execute adapters with rejected TEXT, exact syntax precedence
and an allocation ceiling below an admitted string's length.

Rvalue and multi-argument calls use the owning binding path. When an argument
would copy a `Value`, the `Binding` transition borrows its active TEXT
alternative and checks its byte length before making the copy. Oversized TEXT
returns `limit` at that argument's position. The adapter stops before visiting
later arguments or calling the span-taking operation. A movable `Value` can
transfer its storage directly and follows ordinary statement validation. Copying
an admitted TEXT value costs time and private storage proportional to its length,
up to 1 MiB per copied argument. The private pack stores one cell per host
argument and the admitted owned payloads. Rejecting a copied cell's extent
takes constant time before allocating its payload. Verify both public execute
adapters with maximum-length TEXT and the next byte boundary, and observe which
diagnostic wins when a binding rejection competes with a later conversion or SQL
syntax.

### Commit transitions and ordering

Commit has transient phases `Checking`, `Encoding`, `Preparing`, `Persisting`
and `Publishing`. These are not additional externally selectable modes.

| Source/phase | Guard/outcome | Action and output | Stable destination |
| --- | --- | --- | --- |
| `Inactive / commit` | Context absent | `err(closed)` | Unchanged |
| `ActiveRead / Checking` | Health check observes poison | `err(indeterminate)`; keep owners | `ActiveRead` |
| `ActiveRead / Checking` | Health check succeeds | Release context; return `ok()` without writer mutex, I/O or generation increment | `Inactive` |
| `ActiveWrite / Checking` | Under commit mutex, health check observes poison | `err(indeterminate)`; keep private state | `ActiveWrite` |
| `ActiveWrite / Checking` | An observed table's existence or transient revision differs from `S` | Release context; return `err(conflict)`, with an empty diagnostic if its text cannot allocate | `Inactive` |
| `ActiveWrite / Checking` | Current generation is `uint64_t` maximum | `err(limit)`; retain private state | `ActiveWrite` |
| `ActiveWrite / Encoding` | Dependencies match and generation can advance | Privately merge written tables into current catalog, or guarded reuse of `W` when generations match; validate/encode the next candidate | Continue, or return encoding error with private state retained |
| `ActiveWrite / Encoding` | Allocation fails during a disjoint merge | Destroy the unpublished merge and return `err(limit)` without allocating a diagnostic | `ActiveWrite` |
| `ActiveWrite / Preparing` | Encoding succeeded | Prepare the next candidate's owning publication node before any storage commit. If node allocation fails, report `limit` without allocating a diagnostic | Continue, or return preparation error with private state retained |
| `ActiveWrite / Persisting` | Memory mode | No storage call | `Publishing` |
| `ActiveWrite / Persisting` | File mode, known storage rejection | Discard unpublished prepared owner; propagate error; retain `W`, `S` and authority | `ActiveWrite` |
| `ActiveWrite / Persisting` | File mode, storage returns `indeterminate` | Poison authority, release context and propagate error | `Inactive` |
| `ActiveWrite / Publishing` | Memory mode or successful persistent commit; valid prepared token | Publish the prepared node without allocation, release context and return `ok()` | `Inactive` |

Commit retains a local strong authority owner through the writer lock. The
local candidate owner also outlives attempted generation and revision cleanup,
including when an indeterminate outcome destroys the context. Releasing the
context uses constant additional space and one context deallocation. Existing
owners decide when catalog rows, dependency entries and file resources can
be reclaimed. Retryable errors retain the same context. Verify both successful
commit paths with retained inactive handles, a move that transfers private
writes, and closed diagnostics after release.

A retained candidate following an encoding/preparation/known persistence rejection
keeps its private logical SQL data. Guarded reuse restores attempted generation
and table revisions on failure; a stale disjoint merge uses a separate candidate.
Commit and implicit execution transfer the error returned from persistence without
copying its diagnostic. An indeterminate result must reach the caller even if
allocating another copy of that diagnostic would fail after poisoning the owner.
The conflict decision likewise determines the terminal outcome before formatting
the optional diagnostic. If allocating that text fails, preserve `conflict` and
the completed rollback. The diagnostic uses bounded space and does not retry,
perform I/O or publish a catalog. Check a stale same-table writer under diagnostic
allocation exhaustion, the transaction's subsequent `closed` outcome, and the
exact published state left by the successful writer. The pre-implementation
review checked the guarded conflict transition and the existing diagnostic
fallback used for poison.
Retry rechecks original table dependencies, so it can subsequently conflict with
another writer of a depended-on table. [Concurrent table writers](concurrent-table-writers.md)
specifies the read/write sets, transient revisions and merge admission in detail.
Check an allocation rejection with two disjoint writers and retry the retained
candidate. This uses the same catalog copy and per-table transfers as the
ordinary merge, with constant extra auxiliary space for the failure boundary.

The const prepared owner temporarily aliases a private candidate. **TX-INV-1:** no
mutation occurs while that prepared alias participates in commit; after successful
publication, no mutable owner is used to modify the published catalog. A rejected
unpublished token is destroyed before ordinary transaction mutation resumes.

**TX-INV-2:** all statement and consolidation work precedes commit publication.
**TX-INV-3:** a conflict is terminal, whereas observing poison from a different
writer leaves the observing transaction active until rollback/destruction.
**TX-INV-4:** own indeterminate persistent commit is terminal and is never reported
as proof of rollback. The storage model determines recovery/reconciliation.

The memory visibility event of a successful write is the publication pointer
exchange. Persistent acknowledgement is ordered after storage success and that
exchange. It is incorrect to collapse both into a single asserted physical
durability instant. Read-only commit has no write-publication event.

`Database::execute` composes begin, statement and commit, returning success only
after commit succeeds. `Database::query` takes the single-statement read path
through the same snapshot admission and SELECT implementation. The committed
catalog owner and database handle remain live until SELECT finishes. A one-shot
read has no later writer dependency, so it carries the pin directly.

| One-shot read phase | Admission and outcome |
| --- | --- |
| `Pin` | Check a live handle, acquire the committed snapshot between the two health checks and propagate the existing `closed`, `busy` or `indeterminate` outcome. |
| `Prepare` | With the pin retained, apply the operation health check, parse SQL and admit only SELECT. Parse failure keeps its syntax outcome and another statement kind yields `invalid_argument`. |
| `Read` | Borrow the pinned catalog, parameters and optional workers through synchronous evaluation. A published paged root uses shared file ownership, including an admitted immutable-root transport window. |
| `Complete` | Return the owning result or the existing evaluation error and release the pin. |

Explicit transaction queries still observe their table before evaluation so a
later writer commit can validate it. Verify equality of owning results and
diagnostics with explicit SELECT, pinned reader visibility during publication
and current-root paging after reopen. Matched native measurements compare
repeated one-shot reads of the same data.

## 4. Immutable publication and prepared tokens [I]

For `ImmutablePublication<T, R, A>`, `R > 0` and `A > 0`; the database uses
`R = 128`, `A = 16`. `Q_P = {Unpublished, Published, Destroyed}` starts in
`Unpublished`. Data are atomic published pointer `P`, unique current-node owner
`O`, retired-node owners `Ret`, hazard slots `H[0..R)` and immutable shared values.
`Prepared` has its own `Q_K = {Owning, Empty, Destroyed}`; successful `prepare`
creates `Owning` without changing `P`.

| Event | Guard/action | Output/state effect |
| --- | --- | --- |
| `prepare(null)` | No value supplied | `err(invalid_argument)`; no publication change |
| `prepare(value)` | Non-null value; node allocation succeeds | `ok(Owning token)`; value must obey immutable-alias discipline |
| `prepare(value)` | Node allocation throws `bad_alloc` | `err(limit)` with an empty diagnostic |
| Move prepared token | Valid live tokens | Transfer node owner; source becomes `Empty` |
| Destroy prepared token | Any token state | Release an unpublished node if owned |
| `publish(token)` | Nonempty token and exclusive publisher ownership | Exchange `P`, transfer node ownership to `O`, retire previous owner, collect once; consume token; become/remain `Published` |
| `current_for_writer` / retirement inspection | Publisher serialization held | Borrow current shared owner / inspect count; no ownership transfer |
| Destroy publication | All its operations quiescent | Release nodes; independently retained shared values can remain alive |

The publisher's current-owner borrow requires an lvalue publication. An rvalue
call is rejected by the type system because the returned reference relies on
the publication and its current node outliving the borrow. Reclamation uses
the same initialized, bounded pointer span for linear and sorted membership.
Construction of a diagnostic for a rejected preparation or acquisition may
exhaust memory. In that case the result carries its selected error code and
an empty diagnostic. Slot release and node ownership follow the same failed
transition as when diagnostic text is available.

Publishing an empty token or overlapping publishers is a precondition violation,
not an `err` transition. Debug assertions are not a runtime error-handling API.
At public publisher-operation boundaries, `O` owns `P`, and at most `R` retired
nodes remain; the internal retirement array has `R + 1` positions to accommodate
the new retirement before collection. Initially there are zero retirees.
Each finished scan retains at most one distinct node per observed non-null
hazard slot, so the preceding publisher boundary always leaves room for
another retirement. The `P` exchange temporarily precedes the owning-pointer
transfer, while the prepared token still keeps the new node alive. Collect
after the exchange only, and skip reading hazards when `Ret` is empty.
Reader admission, validating load, release ordering and bounded protection
are unchanged. Reclamation uses the serialized publisher thread after the
new pointer is visible. Verify startup, saturated retirement across successive
exchanges, selective hazard release and a validated reader's owning copy.

For a nonempty retirement set, the publisher can compact the same observations
into an initialized prefix containing only non-null hazard pointers. A retired
node has a non-null address, so equality against this prefix is equivalent to
equality against all observed pointers. The scan still reads every slot once in
the original sequentially consistent order, before releasing any retired owner.
The prefix is local to one collection and holds at most `R` pointers. Duplicate
observations may remain. Retained owners keep their order and the reclaim loop
destroys unprotected owners in the original order. Compare untaken, sparse,
and saturated hazard slots before selecting this refinement.

For dense retirement membership, retain the slot scan and sort only its
initialized, non-null pointer prefix. Use the same strict total pointer order
for sorting and binary search. Equality in that order is address equality on
the admitted native representation. The publisher may observe pointers
published before reader validation, so it only orders addresses and never
dereferences a hazard during collection. Reclaim and compact the retirement
owners in their original order with the same membership decisions, including
duplicate observations and hazards protecting the current generation.

For one completed slot scan, let `S` be the set of observed non-null addresses
and `X` the retirement sequence. Collection splits `X` into the subsequences
`retain_S(X)` and `release_S(X)` by address membership. Within either
subsequence, encounter order is preserved. For a concatenation `X ++ Y`, each
subsequence is the concatenation of the corresponding subsequences of `X`
and `Y`. The empty retirement sequence is the identity. Permuting or
duplicating the observations preserves `S`, so both membership strategies
must produce the same result and release the same owners in retirement order.
A payload destructor is observable at that release only if it drops the last
shared owner. The law holds for fixed observations from one scan. Repeating a
scan can observe different hazards and is a separate transition.

Let `H` bound the slots, `P` count non-null observations and `R` count
retired owners at a scan. Before visiting retirement owners, the publisher
chooses the existing linear membership test when either `P` or `R` is below 64,
with at most `63 * max(P, R)` comparisons. Otherwise the sort and lookup bound is
`O(H + P log P + R log P)`, including the slot scan. The dense route
uses the existing `H`-position scratch array and the native heap-free
in-place sort. Both routes use one scan of sequentially consistent hazard
loads and preserve retirement capacity and snapshot outcomes. Verify both
sides of the crossover, sparse and
saturated controls, duplicate hazards and selective release.
A deterministic witness keeps the same protected nodes in two slot layouts.
The layouts vary the slot order and duplicate count to exercise both membership
strategies on an identical retirement sequence. The witness checks exact
destructor order across selective release, final reclamation and destruction.

An acquisition has transient control states
`Claiming -> Protecting -> Validating -> Copying -> Releasing`, with bounded retry
edges from failed validation to `Protecting`:

1. Scan at most `R` claim flags with strong compare/exchange; no claim gives `busy`.
2. Load candidate `P`, store it into the claimed hazard pointer, then reload `P`.
3. A mismatch retries at most `A` validations; exhaustion gives `busy`.
4. A null validating load after a matching comparison gives `closed`.
5. A matching non-null validating load permits copying the shared value owner
   through the pointer from that load.
6. On every claimed-slot exit, clear its hazard then release its claim.

Claim, hazard store and release are slot operations shared by the reader and
the controlled-schedule test fixture. A successful claim can be followed by
several provisional protection stores. Releasing an owned slot first publishes
a null hazard and then makes the claim available. These actions must stay in
that order so that a later claimant cannot have its protection cleared by its
predecessor. Holding a claim alone does not grant access to the pointed node.

All publication, hazard and claim operations are sequentially consistent.
The validated read in step 2 is the intended snapshot observation event; the
exchange in `publish` is the new-generation visibility event. **PUB-INV-1:** a
node is not dereferenced until protection is validated. **PUB-INV-2:** copying the
shared owner completes before the hazard is cleared. **PUB-INV-3:** reclaim a
retired node only when the collection scan finds no protecting slot. **PUB-INV-4:**
snapshot-value ownership can outlive both its node and publication object.

Address equality can also occur after an unprotected candidate has been
reclaimed and its address reused by a later published allocation. The slot
then protects the allocation observed by the validating load. The first
load supplies the address used for protection and comparison. Only the
validating load supplies the pointer for copying the value. This follows
the storage duration of the validated allocation and preserves the same
observation point, atomic accesses and retry bounds. Use of an earlier
pointer as an address relies on the admitted Apple pointer representation.
[C++23 draft on storage duration](https://timsong-cpp.github.io/cppwp/n4950/basic.stc.general#4)

The generic value/deleter lifetime contract must also permit nonthrowing shared
ownership cleanup. Reclamation can execute that cleanup inside `publish noexcept`;
the template does not turn an arbitrary throwing destructor/deleter into a checked
error. The native catalog's standard-container/value destruction follows that
nonthrowing ownership discipline. Publication adds no node/bookkeeping allocation;
arbitrary user-supplied payload cleanup has its own allocation/progress contract.

Slot bounds constrain simultaneous acquisition handshakes, not the total number
or memory footprint of retained snapshots. Native metadata capability reporting
does not classify shared ownership, deallocation, payload destruction or the
whole acquisition/publication operation as lock-free. A complete weak-memory
refinement/linearizability proof remains an obligation, not an inference from
these event names or from passing tests.

## 5. Single-producer/single-consumer queue [I]

Let logical capacity be `C >= 2`, backing length `N = C + 1`, and wrapped successor
`next(i) = 0` for `i = C`, otherwise `i + 1`. `Q_Q = {Empty, Partial, Full, Destroyed}`
starts in `Empty`. Data are producer cursor `t`, consumer cursor `h`, optional
payload slots and endpoint ownership. At quiescent boundaries, abstract occupancy
is `(t - h) mod N` over mathematical integers, within `0..C`; `Partial` covers
`1..C-1`. This equation is a specification, not overflowing unsigned subtraction
in the implementation.

The endpoints can independently occupy transient `Constructing` and `MovingOut`
phases. A just-constructed unpublished slot is not yet an abstract enqueued item;
a consumed slot is not reusable until the consumer releases its cursor.

| Event | Guard using the operation's observed cursors | Action/output |
| --- | --- | --- |
| `try_push(x)` | `next(t) == observed h` | Return false without moving `x` |
| `try_push(x)` | `next(t) != observed h` | Move-construct slot `t`; release-store `next(t)`; return true |
| `try_pop()` | `h == observed t` | Return empty optional |
| `try_pop()` | `h != observed t` | Move-construct returned item, destroy slot `h`, release-store `next(h)` |
| Destroy | Producer and consumer quiescent | Destroy remaining slot payloads; no future operations |

Each endpoint loads its own cursor relaxed and the other cursor acquire. The
successful producer release is the item-publication event; the successful
consumer release is the storage-reuse event. Full/empty results describe the
operation's atomic observations, not a separately synchronized global size query.
Do not assume an acquire load must observe the latest remote cursor merely
because it is called acquire.

**Q-INV-1:** exactly one producer and one consumer own their endpoints.
**Q-INV-2:** an unread published item is not overwritten, and an unpublished item
is not read. **Q-INV-3:** successful transfer preserves FIFO and exactly-once
transfer of each accepted queue item. This does not make arbitrary resources
referenced by `T` globally unique. **Q-INV-4:** payload move construction and
destruction satisfy the compile-time nonthrowing constraints.

Copy/move of the queue, unsupported payload types and unsupported capacities are
compile-time rejections. Concurrent destruction or a second producer/consumer is
outside the contract. Full/empty is ordinary bounded admission, so this API uses
bool/optional rather than manufacturing I/O or transaction errors. Each attempt
has bounded cursor work without a retry loop, but arbitrary payload work can
block; only index-atomic capability is reported as native lock-free.

## 6. Parallel executor, workers and batches [I]

### Executor and operating modes

`Q_E = {Creating, Idle, Admitted, PoisonedIdle, NoExecutor, Destroyed}`, starting in `Creating`.
Data are an admission atomic flag, protocol-poison flag, `w - 1` owned workers
and at most one borrowed stack batch. Resolved participant bound `w` is fixed in
`1..16` and includes the caller; the executor is neither copyable nor movable.

Create rejects out-of-range `w` with `invalid_argument`, maps allocation failure
to `limit`, and worker startup `system_error` to `busy`. One fixed array owns all
background workers before any thread starts. A caller-only executor needs no
worker array. Partial startup destroys the array and stops and joins each
started worker before freeing its storage.
Successful creation enters `Idle`; a checked creation failure ends in
`NoExecutor`, the factory outcome with no usable executor object.

Admission checks have the following order; the first applicable outcome wins:

| Check | Outcome and state effect |
| --- | --- |
| `count > 1,000,000` | `err(limit)` before admission or callbacks |
| Atomic admission test/set observes an admitted call | `err(busy)` without callbacks or caller-state transfer |
| Admitted caller observes protocol poison | `err(closed)`; gate released on exit |
| `count == 0` | `ok()` without callable invocation; gate released |
| Nonzero count and null invocation target | `err(invalid_argument)`; gate released |
| Otherwise | `Idle -> Admitted`; select caller-only or shared dispatch |

The admission test/set is acquire; its successful false-to-true observation
selects the sole batch owner. RAII release-clears the flag on exit. It protects
the non-atomic protocol-poison field from other admitted callers; it does not
make callback-captured mutable state thread-safe. A zero-item call can therefore
return `busy` or `closed` before reaching its otherwise successful zero-item case.

The C++23 callable constraints admit a nonvolatile callable object with const
invocation and exact void result. Direct function-reference arguments are rejected;
a function pointer or `std::ref` can represent a function. Null function pointers
are checked. Callable state is borrowed synchronously, never copied, moved into
the pool or retained after return. All objects referenced by a callback must
outlive completion of the batch; const invocation alone supplies no race proof.

### Caller-only dispatch

After the admission and callable guards, compute `b = min(count - 1, w - 1)`.
When `b = 0`, `Admitted` enters `RunningSerial` with the same borrowed context and
a caller-local cursor initialized to zero. A successful invocation advances the
cursor by one. At `count`, return success and release admission. If an invocation
throws, its unwind completes on the caller, no later index starts, and the same
callback failure classification returns `limit` for `bad_alloc` or `execution`
otherwise. Admission remains held during every callback, including on recursive
attempts. No worker receives or acknowledges a job in this mode, and no shared
index or cancellation state is needed. The worker count, index bound, callback
ownership, and executor reuse after callback failure follow the shared contract.

The implementation must exercise `b = 0` with one worker and several indices,
and with several workers and one index. Verify successful coverage, recursive
admission, exception outcomes and reuse before adopting the caller-only path.

### Balanced work partitions

For `n` logical items and a limit of `k` ranges, let `r = min(n, k)`.
If `r = 0`, there are no ranges and the only prefix extent is `P(0) = 0`.
A caller that must cover nonempty input with
`k = 0` needs its ordinary path. Otherwise take `q = n / r`, `s = n % r` and
define the prefix extent `P(i) = i * q + min(i, s)` for `0 <= i <= r`.
Range `i < r` is `[P(i), P(i+1))`. The first `s` ranges have length `q+1` and
the others have length `q`. Every range is nonempty and every prefix extent is
at most `n`, so both the product and the additions fit the size type.

For `0 <= a <= b <= c <= r`, concatenating the ranges of ordinals `[a, b)`
and `[b, c)` yields `[P(a), P(c))` in encounter order. An empty subpartition
contributes the identity at its boundary. With `r > 0`, `P(0) = 0` and
`P(r) = n`, so the complete partition covers each item exactly once. The geometry
costs constant space and work to construct and to map an ordinal, without
materializing a range list. It determines coverage for private tasks. A caller
must separately verify its reduction, output ownership and failure order.

### Worker and batch transitions

Worker control is `OwnedUnstarted -> Waiting -> Executing -> Acknowledging -> Waiting`,
with `StopRequested -> Joined` only during quiescent teardown. Worker data include
one nullable batch borrow, `ready`, `done`, `protocol_failed` and its `jthread`.
The slot starts empty. `ready` and `done` initially are false and true respectively.

The admitted caller writes the slot before release-publishing `ready`. The
worker acquires readiness, takes and clears the slot, and consumes the borrow
before release-publishing `done`. The caller acquires that acknowledgment
before reuse. Admission carries that ordering to a different admitted caller.
The admitted caller clears `done` when posting. The same worker release-stores
`true` after finishing that job, and the next post can clear it only after
acknowledgment. An acquire load of `true` completes acknowledgment immediately.
If the load sees `false`, the C++23 acquire wait returns after observing a
different value. During that acknowledgment the only such value is `true`,
so the wait itself acquires the worker's release.
The slot requires no atomic cursor because those edges order every access.
The slot can hold the only job this worker may accept while the gate is held.
The compact handoff eliminates cursor and ring operations. A 128-byte alignment
separates worker cells on the native Apple target without entering the ordering
proof. For `w` participants, worker state owns `O(w)` bytes in one array and each
handoff uses constant storage and work before scheduling or parking costs.

A shared dispatch owns the stack batch and records the contiguous prefix of
workers that accepted a non-null borrow of it. Channel, wake and acknowledgment
state are private to each worker. The dispatch may retrieve the captured
exception only after joining that prefix. On exit before normal completion,
it cancels the batch, wakes the prefix if posting had not yet finished, and
waits for acknowledgment before destroying the batch. Cleanup records a
channel failure under the same executor admission. The dispatch retains
constant auxiliary state, visits at most the admitted worker bound during
cleanup and allocates no storage.

If `p` workers accepted the batch, wake and acknowledgment both cover exactly
the worker prefix `[0, p)`. For any split of that prefix, acknowledging both
subranges in order discharges the same borrow obligations as acknowledging
the entire prefix. The empty prefix has no obligations. The channel-failure
summary is the logical OR of the individual acknowledgment failures and the
incoming poison flag. A true summary never short-circuits acknowledgment of
the remaining workers. Only after every acquire may the caller clear the
prefix or release the batch.

A batch has phases `Posting`, `Running`, `Cancelling`, `Joining`, `Returning`.
Its data are `count`, borrowed callback context/trampoline, atomic next index,
cancellation flag, single-winner exception capture and posted-worker set.
An immutable claim width also belongs to each admitted multi-participant batch.

1. Select the `b > 0` background workers, confirm each handoff slot is empty
   and reset its done flag before posting a borrowed batch job. No worker is
   woken until posting finishes. A nonempty slot cancels the batch and poisons
   the executor.
2. Wake every successfully posted worker using release-store/notify on its ready
   flag; the caller also executes the index-claim loop.
3. An executor claims a contiguous range using relaxed atomic fetch/add. Batches
   below 512 indices use width one. Larger batches use
   `clamp(count / (participants * 32), 1, 32)`. Each participant clips a
   successful claim to the batch extent and observes cancellation before every
   invocation within the range. Claim intervals are disjoint by atomic
   modification order. A participant makes at most one terminal claim.
   The cursor remains bounded by `count + 17 * 32`.
4. A thrown callback requests cancellation. One atomic-flag winner stores the
   exception pointer. Other already started callbacks continue; a callback can
   still begin if its cancellation check did not observe the request.
5. Each posted worker finishes its last batch access, drops its local borrowed
   job and only then release-stores its pool-owned `done = true`. Its subsequent
   notify touches worker lifetime, never the releasable stack batch.
6. The caller acquire-observes all posted done acknowledgements. It then classifies
   a captured `bad_alloc` as `limit`, another exception as `execution`, or a
   protocol failure as `closed`; otherwise it returns success.

A detected channel-post failure occurs before any worker wake or caller execution;
cancellation therefore prevents callbacks for that failure path. A worker's
unexpected empty channel is instead detected during execution and can coexist
with callbacks already performed. Neither case is silently converted to success.
If an exception and protocol poison coexist, callback-error classification precedes
the final poison check; subsequent batches still encounter `closed`.

Worker creation, admission and completion keep their selected error code when
allocating its message fails. The executor returns an empty diagnostic in that
case. Diagnostic construction on the completion path occurs after all posted
workers acknowledge the batch. The fallback needs constant auxiliary space and
never retains callback state. Verify caller-only and worker-backed batches under
sustained allocation failure, including rejection, exception mapping and pool reuse.

**E-INV-1:** at most one admitted batch owns the worker channels.
**E-INV-2:** on success, every index in `[0, count)` has exactly one callback
invocation; on cancellation, claims need not equal invocations or cover that set.
**E-INV-3:** no callback accesses borrowed context after the method returns.
**E-INV-4:** batch destruction follows every posted worker acknowledgement.
**E-INV-5:** destruction stops/wakes/joins workers before freeing their handoffs and
control atomics; no call overlaps executor destruction.

Worker wait/notify, thread scheduling, callbacks and joining can block. Return
requires callbacks to finish and workers to receive scheduling opportunities;
there is no bounded wall-clock, fairness or whole-executor lock-free guarantee.
Competing exception classes can yield `limit` or `execution` according to the
first captured failure. No deterministic task-to-thread assignment, callback order
or failed-index selection is specified.

Claim coalescing refines the same synchronous contract. Partitions require no
new shared state, CAS retry or work transfer among workers. Successful batches
cover the complete index extent, including uneven final claims. Cancellation
can leave some claimed indices uninvoked. The borrowed-callable contract
requires progress under arbitrary eligible invocation order. Native witnesses
exercise exact-once visits in both modes, failure followed by reuse and guarded
callback destruction. A default for wide claims requires native paired timings
on large batches of cheap independent work and short-batch controls.

The balanced partition witnesses derive small expected lengths by distributing
items one at a time and check all prefix endpoints against that independent
oracle. Maximum-size witnesses exercise the final join between adjacent ranges
and a partition with one item per range. These checks cover arithmetic and
geometry. Worker lifetime and cancellation have separate native witnesses.

## 7. Catalog, table layout and consolidation [I]

This section models the resident catalog owner and its private column
construction. The durable owner uses the separate [paged consolidation model](v3-paged-consolidation.md),
including its checked retained row-backed placement transition. Both settle
selected-table dependencies and publish one catalog transaction.

A catalog is `(g, tables)` and a table is `(schema, intent, base?, delta)`.
The modes `ROW`, `COLUMN`, `HYBRID` are persisted intent, not three independent
databases. `AUTO` exists as an enum/reserved SQL spelling but is rejected; it is
not an operating mode of accepted catalogs. No current SQL operation changes a
table's intent after creation.

Use `Q_L = {Empty, DeltaOnly, BaseOnly, Mixed}` for stable logical layout classes.
`Empty` has no records; `DeltaOnly` has delta records and no base records;
`BaseOnly` has positive base rows and empty delta; `Mixed` has both. Record absence
is classified by row count, not merely by whether a shared pointer is non-null.
Creation starts in `Empty`. Transient private layout states are `Materializing`,
`BuildingColumns` and `InstallingBase`; they are not externally visible snapshots.

| Operation on a private candidate | Data/layout effect |
| --- | --- |
| CREATE | Install checked schema/intent with empty base and delta |
| INSERT | Append checked rows to delta and validate the combined base and delta through borrowed rows before installing the candidate |
| UPDATE | Detach affected [delta blocks](delta-row-ownership.md) for a row-only table or materialize a table with a base. Evaluate assignments against each original row and stage the coerced values before replacing its cells. Install the validated delta according to the [mutation ownership model](borrowed-select-input.md#private-mutation-input-i) |
| DELETE | Borrow base and delta for predicate evaluation, copy surviving rows in order, then install the private row delta. A delta-only zero-match delete retains its existing row owner and write observation. |
| SELECT | Borrow the checked base and delta through logical ordinals. Eligible parallel schedules materialize rows or count matching cells across separate ranges. Returned values own storage. |
| Consolidate with ROW intent or empty delta | Skip that table |
| Consolidate eligible non-ROW table | Build a new private column segment from existing base rows followed by delta rows, then install it and clear delta |

Catalog acceptance requires the checked schema/codec/execution invariants, including
at most 128 tables, 10,000 columns per table, 1,000,000 rows per table, 30,000,000
cells across the catalog, 1 MiB text bounds and a 320 MiB logical catalog byte limit.
The [client contract](../client-semantics-v1.md) defines separate query and statement
limits. Every
base column has its segment row count; delta rows match schema width; primary keys
are non-null and unique over base plus delta. Persisted/validated real values must
be finite. These are acceptance conditions, not assumptions about arbitrary
user-constructed `Value`, `Row` or internal structs before validation.

Consolidation starts from a private copy of a pinned catalog. By default it
uses a parallel batch for a table when `w > 1`, the table has multiple columns
and it meets the configured combined row threshold, 256 by default. The
[catalog-wide model](catalog-wide-consolidation.md) and [range model](parallel-consolidation-ranges.md)
specify the separate schedules and their error outcomes. Eligible work lazily
creates the executor. Executor admission `busy` falls back to serial because
that outcome precedes every callback.

Each column job copies its base values and the corresponding immutable delta
values into its own output. Shapes remain stable through the join.
**L-INV-1:** delta and base cells remain immutable during transformation.
**L-INV-2:** every worker finishes before installing the new base or clearing
delta. **L-INV-3:** within a column, base-then-delta row order is preserved; no SQL
output-order promise follows from that implementation order. **L-INV-4:** publication
still passes through the transaction generation check and persistent commit.

If no table changes, preparation returns success with no private catalog and
the operation releases its temporary transaction without committing. Otherwise,
allocation, transformation and installation into the private candidate all
complete before entering the commit protocol. Allocation failure during that
preparation returns `limit` after all posted work acknowledges completion. The
caller discards the private candidate, including any earlier installed segments.
There is no new traversal or retained state at the allocation boundary.

Commit publishes all captured eligible tables together. A revision conflict on
any selected table rejects the whole operation. Commit retains its own outcomes,
including `indeterminate` after an uncertain storage result. Verify allocation
cuts across caller-only and worker-backed preparation while a separate writer
pins the original table revisions. Failed preparation preserves those revisions
and the writer can subsequently commit its own edit.

## 8. Value, row and query-result ownership [I]

`ErrorCode` is the finite outcome tag set declared in
[error.hpp](../../../include/glifistore/error.hpp): `syntax`, `unsupported`,
`invalid_argument`, `constraint`, `conflict`, `io`, `corruption`, `busy`, `limit`,
`closed`, `indeterminate` and `execution`. `Error` owns its message and carries
an optional-in-meaning offset whose stored default is zero. Those diagnostic
fields are not a transaction state or an additional recovery protocol.
`Result<T>` is exactly `std::expected<T, Error>`: its value/error alternative
must be checked before access. This representation alone enforces neither error
handling nor lifetime of a borrowed value held inside its success alternative.

`Value` is a discriminated value of NULL (`monostate`), `int64_t`, double, owned
string or bool. It has a finite alternative tag and a data domain, not a protocol
state machine requiring an error result for every observation. SQL type validation
occurs at the accepting component boundary; constructing a public variant by
itself does not enforce catalog validity.

A caller can leave the public variant without an active alternative after a
throwing alternative construction. Parameter validation rejects this state with
`invalid_argument` at the argument's existing validation point. Caller ownership,
SQL parsing order and transaction observation are as specified in section 3.
The rejection installs no statement candidate. SQL NULL continues to be the
active `monostate` alternative. Native verification compares direct and explicit
SQL calls and confirms the rejection preserves preceding private changes.

`Row` owns its vector of Values. A `QueryResult` owns column names, rows and its
affected-row count, independently of transaction/database/source-text lifetime.
Ordinary copying duplicates value ownership; moving transfers it according to the
standard containers' contracts. Iterators and references are borrowed views.

`Row::get<T>(i)` has the transition relation:

- Unsupported `T`: C++ constraint rejection, not a runtime error.
- `i >= values.size()`: `err(invalid_argument)`, row unchanged.
- Valid index but different alternative: `err(invalid_argument)`, row unchanged.
- Matching alternative: `ok(reference_wrapper<const T>)`, row unchanged; no
  conversion or value copy, including for NULL and strings.

The successful wrapper does not own or extend row lifetime. Row/value mutation,
relocation or destruction can invalidate it. A client must retain the owning
result/row and respect those operations; the database's snapshot owner does not
rescue a dangling reference into a destroyed result.

## 9. Composition obligations and explicitly proposed work

The product model is an interleaving composition of these components plus storage
and SQL frontend relations, synchronized on checked outcomes, ownership handoffs
and publication events. Disjoint mode dimensions do not justify ignoring shared
ownership or memory-order obligations. In particular:

1. Prepare allocation precedes the persistence boundary; publication after storage
   success consumes a valid owner without allocating.
2. A snapshot acquisition releases its hazard only after obtaining shared lifetime.
3. Statement-candidate installation and committed-generation publication are
   distinct events with different visibility scopes.
4. Worker completion precedes release of callback/batch/private consolidation state.
5. Poison and conflict outcomes preserve their different lifetime/retry semantics.

The transition tables are reviewable baseline obligations. They do not establish
coverage of every possible C++ exception, all atomic executions, storage faults or
client misuse. Tests in [engine](../../../tests/engine_tests.cpp),
[catalog](../../../tests/catalog_tests.cpp),
[publication](../../../tests/publication_tests.cpp),
[queue](../../../tests/concurrency_tests.cpp),
[parallel](../../../tests/parallel_tests.cpp) and
[properties](../../../tests/property_tests.cpp) exercise subsets of them; passing
tests do not discharge the full invariant set by implication.

**[P]** Explicitly future work includes bounded weak-memory/state exploration,
machine-checked refinement to implementation, complete allocation/I/O fault
matrices, aggregate retained-snapshot admission, deterministic schedule replay,
per-record MVCC and serializability, general parallel SQL, background consolidation
and AUTO migration. Each requires its own pre-implementation states, modes,
guards, ownership, failure and verification obligations. None is enabled by
assigning it a state name in this baseline.
