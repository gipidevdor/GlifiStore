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

## V3 file, WAL and page cache

The [V3 pager model](v3-file-foundation.md) defines the admitted file owner,
main and WAL admission, and commit and recovery outcomes. The
[page-cache model](v3-page-cache.md) defines pin lifetime, eviction and
page incarnation checks. The [public SQL publication model](v3-public-sql-publication.md)
composes the pager and the logical catalog.

The [archived Foundation models](https://github.com/gipidevdor/GlifiStore/blob/8a004c20f530151a4fdf59fbe01f997856e1c95d/docs/spec/models/storage-foundation.md#snapshotfile-main-file-and-wal)
preserve the earlier snapshot and independent pager designs.

## Arena

**[I] Sources:** [API](../../../include/glifistore/memory/arena.hpp),
[implementation](../../../src/memory/arena.cpp).

`Q = {Constructing, Ready, Allocating, NoHandle, Destroyed}` and `Q0 = {Constructing}`;
`D = (capacity, used, high_water, outstanding_borrows)`. Modes are fixed budget
and thread confinement. `outstanding_borrows` is a specification variable for
client lifetime obligations, not a runtime ownership registry.

| Event | Guard and transition |
| --- | --- |
| Construct with capacity `C` | Acquire one owning array of `C` uninitialized bytes, or no allocation for zero capacity. On success enter `Ready` with `used=high_water=0`. Standard allocation exceptions can escape construction. |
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

The arena lends storage for callers to initialize through their PMR
allocations. Construction performs one allocation for positive capacity with
no byte traversal or eager first touch. It retains `C` bytes of capacity and
constant owner and counter state. Bump allocation admits the remaining extent
before forming its pointer. The alignment routine subtracts only the padding
from the initial available count. After it succeeds, the remaining count
also covers the effective request. Subtracting the residual space from
`C` produces the next cursor without pointer subtraction or unchecked
growth. Verify zero-byte requests, aligned and exact-fit allocation,
overflow-size rejection, reset, and PMR value initialization.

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
delegating to those fixed-extent operations. The guards establish a suffix at
the requested offset and its complete fixed-width prefix. Both are synchronous
views of the original byte owner. Private snapshot helpers encode the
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

### Ordered WAL frame inspection

The [frame cursor](../../../src/storage/wal_frame_inspection.hpp) borrows a
source and an inspection strategy. Paged recovery enters after admitting
the complete physical WAL extent. For first frame offset `o`, frame count
`n` and positive wire width `w`, this establishes the representable frame
interval `[o, o+n*w)` before any frame read. Checked WAL extents and quotas
bound every frame ordinal.

The cursor begins with offset `o` and `n` remaining frames. As long as frames
remain, it takes `min(4, remaining)` and borrows just their bytes in one
fixed scratch range. The pending suffix begins at the end of the consumed
prefix. Advancing by a complete batch extends that prefix and decreases
the suffix by the same count. By induction the borrowed ranges partition
the frame interval and each successful inspection sees frame `i` at
`o+i*w`. No header, footer or later range enters the scratch prefix.

| State and result | Transition |
| --- | --- |
| Cursor-empty | Return success without a read or inspection. |
| Batch read succeeds | Inspect frames in order. The first inspection error terminates the scan. After the whole batch succeeds, advance to the next range. |
| One-frame read fails | Return its error before inspection. |
| Multi-frame read fails | For that batch only, read and inspect individual frames in order, discarding the partial batch bytes. Return the first single-read or inspection error. If every single read and inspection succeeds, return the original batch error. |

The span lent to the strategy lives only through the inspection call.
The strategy keeps format-specific ordering state and private candidate
bytes. Admission, root and footer checks, and publication stay in their
respective owner sequences. On rejection the owner discards all private
results. The cursor preserves existing I/O and first-error order and
needs four frame widths of scratch and constant metadata. For `n` accepted
frames it performs `ceil(n/4)` logical reads and `n` inspections. A terminal
failed batch can add at most four reads. It neither allocates nor schedules
workers. Existing checks perform all byte work.

A checked live staged commit can lend a larger, separately admitted scratch
span. The same cursor partitions the range by that capacity. On a failed
larger read it settles the corresponding ordinary four-frame windows before
returning the earlier reached diagnostic or its original transfer failure.
See the [live transport model](v3-bulk-commit-transfer.md#larger-staged-transport-window).

The [foundation witness](../../../tests/foundation_tests.cpp) observes
positions, widths, inspections and error results after admitted success,
terminal single reads, multi-read fallback, and competing read and
inspection errors. The format-specific recovery witnesses check candidate
discard and exact image bytes.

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

DATE, TIME and signed zone offsets share a positional decoder for fixed
decimal fields. The enclosing shape admits one to six field bytes. The
decoder accumulates `n := 10n + digit` and a validity bit in one pass. Each
input byte maps to a value in `0..255` for accumulation and only ASCII
`0..9` keeps validity, so even rejected six-byte fields fit `unsigned` on
the native target. A numeric field reaches calendar or clock checks only
after the required digits have been admitted. A field spelling error in
DATE therefore precedes any invalid Gregorian component. Decoding uses
constant temporary state and performs no allocation or I/O.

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
[V3 storage](../../../tests/paged_storage_tests.cpp),
[public database](../../../tests/v3_public_database_tests.cpp),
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
