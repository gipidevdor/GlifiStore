# Shared operator memory and spill authority [P]

- Proposed refinement of `GFS-FINAL-PAGED-HTAP-001`, `GFS-OPT-001` and
  `GFS-PARALLEL-001`.
- Composition [worker ownership](engine-concurrency.md), [paged SELECT execution](v3-paged-select-execution.md),
  [paged statement results](v3-paged-statement-results.md) and
  [logical work proposal](relational-logical-work.md).

The implemented operators use bounded page windows, private paged row
owners, per-operation limits, and bounded cache lanes. A shared operator
memory authority would make optional resident working storage compete
within a database-wide admitted budget. Reservation failure permits a
defined paged strategy when its own input, output and spill bounds hold.
It does not reduce the admitted SQL row, cell or value limits merely
because a resident representation is unavailable.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Operator or worker batch preparing a finite shape | Measure checked persistent, resident optional and private staging ownership separately. Request credit before allocating resident pages or cells. | Exact bounded reservation, or admission to a separately checked spill strategy. |
| Resident owner constructed | Associate the reservation with its actual owning buffer, generation and lifetime. Release only after the final borrow or worker acknowledgement. | Shared authority accounts for retained and active bytes once. |
| Resident pressure, spillable owner with no borrowers | Prepare and validate paged output privately. Replace the resident owner only after its complete spill succeeds, then release its credit. | Identical values, order and failure/state contract. A failed transfer preserves the preceding admitted owner. |
| Immutable page or segment pinned by an operator | Keep the exact owner and its charge until the read retires. Unrelated safe owners may be selected for eviction. | No eviction of borrowed data or resurrection of an expired owner. |
| Multiple operators or readers admitted | Partition independently checked work into bounded requests. Never block on another credit while retaining a conflicting worker acknowledgement or holding an I/O callback lock. | A bounded execution or the documented physical-resource outcome. |
| Operator completion, cancellation or failure | Retire all callbacks and borrows, close private scratch, and release the exact reservation. | Owning SQL result or the existing failed-statement outcome. |

## Implemented statement-local resident relational row admission

The database owns a four MiB pool of optional resident relational row
credit. Before preparing a file-backed relational query, the admitted
read lane acquires a claim of up to one MiB from this database's pool.
The pool uses a short mutex-protected subtraction of the lesser of the
remaining credit and the statement cap. Every claim has one synchronous
owner. No claim waits for credit to become available. A zero-byte claim
is valid and uses the existing checked private paging route for all owned
rows. The statement constructs a thread-confined row credit authority of
exactly the claimed size before preparing the named-source catalog and
retains it through retirement of source rows,
intermediate joins, derived operands, temporary projected-range candidates,
ranked inputs and retained expression-subquery rows. These operators share
admission even when their local row stages remain distinct. The stage-local
128 KiB allowance still applies. The local authority is thread-confined to
the paged statement's existing synchronous scratch owner and has no wait,
lock or retry transition while adopting rows or promoting their prefix.
The database-pool claim is constructed before the statement-local owner
and retires after all row owners, sources and subqueries have released the
statement's credit. The pool mutex neither encloses nor acquires a read
lane, file gate, I/O, allocation, worker or callback. Its acquisition and
release take one short bounded arithmetic update under exclusive mutex
ownership; no operation waits for another claim's release. The claim does
not outlive the database owner. The sum of live claims and available pool
credit is exactly four MiB. Borrowed private-transaction sources contribute
no owned row capacity. A completed `QueryPages` owner can outlive the
statement, so its independent resident/spill allowance and final output
ownership remain outside this authority, as do the direct single-table
executor, memory-backed execution, persistent storage, page-window memory,
join pair coordinates, maps, final result sorts and DML staging. The bounded
right JOIN key and ordinal allocations below now participate in the same
claim. Database-wide admission for the other owners remains proposed above.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Candidate owning row, stage and authority available | Check actual retained `Value` allocation capacity and TEXT capacities including terminators, with checked remaining-byte arithmetic. Determine the next descriptor capacity before allocation. Reserve its complete newly allocated descriptor array and the adopted row payload while any old array remains live. | A private lease covering both arrays and the incoming adopted row, or decline without changing the owner or row. |
| Descriptor replacement reserved | Allocate an exact array of `Row` objects, transfer its previously admitted rows by nonthrowing move, retire the old descriptor array and release that array's credit. | Stable existing row ordinals with only the new allocation and retained payload charged. Allocation rejection releases the new reservation and declines before moving any row. |
| Newly admitted row | Move its existing payload into the reserved slot and advance size. | Same resident row and typed encounter order. The statement lease records the actual retained capacity. |
| Local or shared credit cannot admit a complete row | Use the existing checked private paging transition, retaining the preceding lease while its source rows are still borrowed. Release the resident row owner only after its complete prefix transfer. | Complete promoted stage with no remaining retained row credit; an ordinary physical transfer failure rejects without a published prefix. |
| Owner completion or cancellation | Retire the row array and every contained payload before releasing its lease. | Exact reusable credit on the same live authority. A moved stage transfers its lease and sole owner together. |

The credit measures retained C++ allocation payload, including row descriptor
capacity and adopted cell and string capacities. Small string capacity may
be charged conservatively even when embedded in its value. Allocator metadata,
stack frames, the currently evaluated temporary row, cursor source pages and
private paging windows retain their other bounded ownership contracts. During
promotion, resident row credit remains held until every prefix transfer has
completed. One complete resident array construction uses O(C) time for C
slots, and geometric growth bounds the total successively created slots by
O(R) for R admitted rows. Admission and credit mutation are O(1) except for
examining the candidate's W typed cells. No structure proportional to the
catalog size is added. Every active lease names one authority; a statement
cannot transfer one to a later statement or a worker. The full logical SQL
budget and first-error order continue to govern both resident and spilled
representations. Exhaustion of the optional credit does not constitute a SQL
limit or busy error.

Check below, at and above shared credit capacity, failed adoption preserving
both owners, exact reuse after owner destruction, empty and wide rows, and
competing named operands forcing promotion. Compare resident and paged SQL
outputs and exact first failure. Admit five or more overlapping independent claims, including
a zero-credit spill, then release and reacquire an exact claim. The combined
resident row retention of these relational operators across concurrently
executing statements is bounded by the four MiB database pool, including
simultaneous descriptor replacement. The bound does not establish a total
process RSS limit or a progress guarantee for filesystem operations.

## Fixed-width resident operator rows

A checked, indexed private row owner whose complete schema proves nonnull
BIGINT columns can retain rows as adjacent native signed cells. The row width
is constant, established before admission. This carrier uses the existing
128 KiB stage cap and statement-local lease. Generic values and nullable
schemas retain the ordinary row owner. Output pages, whose lifetime can
exceed the statement, retain their existing forward-only contract.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Checked complete row, known positive width | Compute the allocation extent from the admitted width and capacity before allocating. The row is an encounter-order span of signed cells. | Every live row maps to `[ordinal × width, (ordinal + 1) × width)`; the logical row and SQL debit are unchanged. |
| Current capacity suffices | Copy the complete incoming span or transfer the immutable checked inline stream into the next row. Advance the count only after all cells are initialized. | A complete new resident row. Reads borrow the native span or box into caller-owned scratch. |
| Resident growth needed | Reserve the entire new native capacity against the existing lease and stage bound while the old capacity stays live. Allocate for overwrite and copy only initialized preceding cells. Retire the old allocation before returning its credit. | Identical prefix and next available row, or decline with the preceding owner and initialized extent unchanged. |
| Growth declined | Promote the complete resident prefix to existing typed private pages or the checked fixed-width spool. Keep the resident lease until the transfer completes. Append the current complete row in encounter order. | Identical prefix and row coordinates, or ordinary physical failure with no visible partial statement result. |
| Read, retirement | Resolve a complete row using its checked ordinal; do not retain a borrowed native span across growth/promotion. Retire the allocation before releasing credit. | An equivalent native or boxed value; no resident byte or borrowed pointer survives the owner. |

The representation is local to a synchronous statement and never persists
native object bytes. Growth costs amortized O(R × W) for R rows and W cells
per row, plus O(R × W) first-prefix spill work for one promotion. The old and
new allocation capacities compete under the same stage and statement lease;
no per-row descriptor or boxed `Value` allocation is retained. The bounded
single-row transfer scratch and private page windows keep their existing
temporary ownership contracts. Credit decline performs no extra source
traversal before the ordinary spill. Selection of the carrier does not alter
the SQL row/cell limit, comparison order, work charge, NULL policy, or public
result ownership. Check partial/exact/zero credit, allocation refusal, signed
extrema, promotion with a complete prefix, and ordinary nullable execution.

## Bounded resident right JOIN scratch

Once both input row owners are available and the ordinary right visit debit
has succeeded, an independent file-backed equality JOIN can use part of its
existing statement credit for the complete optional right permutation or a
complete fixed-width BIGINT key cache. These owners retain native signed
cells or unsigned encounter ordinals. The existing page-window route remains
available if admission declines. This extension also applies to the single
BIGINT key cache. A physical strategy owns either its exact resident allocation
or its private paged representation for a given array throughout the stage.
The ordinary resident vectors on their existing small and memory-backed paths
remain governed by their original bounds.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Eligible existing paged array, known bounded count and lane width | Ensure the count is nonzero and the complete native extent fits the remaining statement credit before multiplication. Reserve the exact array payload before allocating it for overwrite. | A lease and owner, or a decline before traversal or logical debit changes. |
| Allocation declines | Return the complete reservation. | The ordinary checked paged allocation or existing fallback proceeds; no newly resident bytes remain. |
| Both keys and ordinals may coexist | Account for the ordinal reservation first and then the key reservation using the same authority. Each owner is independently admitted for the complete checked extent. | The two arrays and retained named/derived rows spend disjoint credit. Mixed resident/paged matching is permitted. |
| Matching | Keep the exact key extent and initialized ordinal prefix. The selected storage lends each reached coordinate through the same comparison callbacks. | Original comparator and ordered SQL work. The resident source and the shared credit do not transfer to parallel workers. |
| Completion or rejection | Retire the allocated array before the lease releases its bytes, including stack unwinding. | Full reusable credit on the same live statement authority. |

For `R` right rows and `K` key lanes the optional ordinal reservation needs
`R × sizeof(size_t)` bytes and the signed key reservation needs
`R × K × sizeof(int64_t)` bytes. Both admission checks reject extent overflow
and are constant-time before allocation. Allocate for overwrite and touch
only rows whose original key read and ordinal inclusion succeed. Non-present
keys create no admitted ordinal. The operator writes initialized cells before
any read of the corresponding admitted ordinal. The byte cap includes every
allocated element, even if NULL keys leave slots unused. The lease owns the
exact allocation and retires it before releasing credit. An unsuccessful
resident attempt adds at most one bounded attempted allocation and no source
traversal. The existing page window count, temporary tuple scratch and output
admission remain separate. Combined optional resident row, permutation and key
payloads cannot exceed one MiB per statement or four MiB across the database.
The strategy replaces the reached paging owner, so no additional page windows
are allocated for the same resident array. Retain the checked underlying
sort schedule and all logical limits for either representation.

Verify exact admission at the byte boundary, refusal above it and with competing
row/array reservations, a zero-credit claim, checked count overflow, and exact
reuse on retirement. Include matched comparisons on the ordinary and paged
permutations, nullable compound keys, skewed and empty operands, finite exact
work-limit rejection and one larger spill case. Record both latency and peak
resident memory on paired native measurements.

## Proposed database-wide extension

Credit accounting must include capacity, not only logical payload. Work
buffers that coexist during a spill, merge or ownership transition have
separate reservations before the transfer begins. Credits for persistent
storage I/O, decoded values, joined coordinates, sorting, hash partitions
and result ownership are independently bounded. Shared immutable ownership
counts one retained allocation while each live borrow has a bounded
participant/pin credit. No accounting structure is proportional to the
logical catalog size without an admitted paged representation.

The synchronization order places admission before owner construction and
never holds the credit mutex across allocation, I/O, callback execution,
join or worker acknowledgement. A failed speculative resident admission
adds bounded preparation before spill/fallback and cannot consume logical
SQL work or alter the first reachable SQL error. Physical-resource limits
have their own client-contract order. A proof must account for both paths
at the largest admitted input and for simultaneous retained snapshots.

Qualification must include several concurrent analytic queries and mixed
writers, with just-below, exact and above-resident budgets, skewed hash
partitions, malformed or failed scratch I/O, cancellation and old pinned
epochs. Record end-to-end throughput, tail latency, resident and scratch
peaks, live reservations, and time to the first completed result. The
current completed-statement `QueryPages` ownership contract remains in
force. A public streaming cursor needs a separate late-error, cancellation
and snapshot-lifetime model.
