# Prepared BIGINT filter and count on Metal

- Status: [I] private macOS experiment implemented after model review
- Requirements: GFS-PLATFORM-001, GFS-OPT-001, GFS-CPP-POLICY-001
- Authority: [platform boundary](platform-boundary.md), [filtered BIGINT count](filtered-bigint-count.md)

## Workload and boundaries

The input is a pair of typed BIGINT columns of equal length `n`, together
with `q` threshold pairs in caller order. Each column can have its own
validity bitmap. An empty bitmap means all rows are valid. A supplied bitmap
contains exactly `ceil(n / 64)` words, with bit `i % 64` of word `i / 64`
set when row `i` is valid. Tail bits are outside the logical row extent.
For threshold pair `j`, the result is

`count[j] = # { i | i < n, valid(left, i), valid(right, i), left[i] > left_min[j], right[i] > right_min[j] }`.

Both comparisons use signed 64-bit integer ordering, with strict inequality
at equal values. Excluding an invalid lane agrees with the membership of
`WHERE left > left_min AND right > right_min` in SQL. The owner copies both
column values into a prepared batch and derives the intersection of the two
validity bitmaps. Subsequent calls borrow thresholds and the result extent,
and read the same prepared batch until another successful preparation.
The experiment measures typed columns and independent reductions. Binding,
snapshot capture, typed materialization from stored records, SQL evaluation
budget enforcement, and query dispatch are outside this boundary.

## State and transitions

`M=(Q,D,Σ,→,Q0,Inv,Out)` has `Q={opening, ready, prepared, encoded, submitted,
inactive, closed}` and `Q0={opening}`. Opening an experimental context on macOS
fixes its tiling and placement modes. Data includes the native pipelines, queue and buffers, optional active
row count and bitmap flag, and temporary per-call arguments. One owner holds
the native resources. Input views live through `prepare`, and threshold and
result views live through `count` with disjoint referents. Callers serialize
use, movement and destruction of each owner. Neither call retains views.

| From / guard | Event and effects | Outcome and next state |
| --- | --- | --- |
| `opening` with macOS 11 or later, unified Apple family 7 or later, and admitted pipeline limits | Compile Metal Shading Language 2.3 kernels, create queue and pipelines, allocate buffers for maximum work | Deliver owner in `ready` with no active batch. Device or pipeline shape outside admission yields `unsupported`. Startup resource or native failures release the acquired resources and return the corresponding error. C++ owner allocation failure returns `limit` with optional diagnostic text. |
| `ready` or `prepared`, valid equal extents `0 <= n <= 100,000` | `prepare` copies the available rows and intersects the supplied validity information | `ok`; enter `prepared`, including the empty batch. |
| `ready` or `prepared`, invalid prepare shape | Check limits, column lengths and bitmap extents before any native writes | `limit` or `invalid_argument`; retain the previous state and active batch. |
| `prepared`, matching result extent and `0 <= q <= 128` | Complete empty work on the host. For automatic placement with one pair, scan the prepared shared bytes. Otherwise copy threshold words and encode direct one-tile completion or the two reduction dispatches with a buffer barrier. | `ok` in `prepared` after host completion, or enter `encoded`. Failed command or encoder creation returns `execution` with the prepared batch and caller output intact. |
| `encoded` | Commit one command buffer | Enter `submitted`. |
| `submitted`, successful completion | Wait for completion, then copy exactly `q` counts from the shared result buffer | `ok`; reenter `prepared`. |
| `submitted`, failed completion | Wait concludes with a native error. Caller results and prepared buffers remain available for the next operation. | `execution`; reenter `prepared` without writing caller output. |
| Any `count` lacking active preparation or with invalid extents | Check the threshold limit, owner/prepared state and output length before command encoding | `limit` or `invalid_argument` with state and caller output intact. |
| `ready`, `prepared` or `inactive` | Observe reserved numerical Metal buffer bytes | Return total capacity of the owned buffers, or zero for an inactive owner. State stays the same. |
| `ready`, `prepared` or `inactive` | Transfer all resources and batch metadata on move, or release owned resources on destruction | The source becomes `inactive` on move. `inactive` rejects preparation and counting. Destruction enters `closed`. |

## Safety, bounds and progress

- In the default mode, each first-dispatch group covers one contiguous tile
  of at most 1,024 rows and one threshold. Its 128 threads partition row offsets
  into disjoint stride classes. A thread tests bounds before reading a row or
  bitmap word. SIMD-group sums are combined in threadgroup storage. Both
  pipelines admit a thread execution width of 32 and at least 128 threads per
  threadgroup.
- For multi-tile work, the group leader writes one partial per logical threshold into the private
  working buffer.
  The encoder barrier orders all partial writes before the second dispatch.
  Each second-dispatch group reduces at most 98 initialized partials into a
  single result. Replacing prepared data or changing `q` does not require
  clearing scratch because every consumed word is written by that call.
- Maximum preparation holds two arrays of 100,000 signed values and one
  bitmap of 1,563 64-bit words. Scratch holds at most `98*128` unsigned
  32-bit partials and outputs at most 128 unsigned 32-bit counts. Native
  buffer capacity is under 2 MiB plus Metal object overhead. Copied inputs
  are transient and use the admitted little-endian host representation.
  Transfer layouts contain only scalar typed words.
- A call performs at most 12.8 million row/threshold evaluations and two
  native dispatches. No sum exceeds `n`. This bound is for independent
  reduction fixtures and does not replace the executor's SQL limits.
  There is one terminal wait and no cancellation or retry loop. Its progress
  depends on native command completion, with no wall-clock guarantee.

## CPU comparison modes

The borrowed CPU mode validates the same row limit, equal column extents,
bitmap shapes, threshold limit and equal result extent before writing any
counts. Both input views and the disjoint result remain live for the call.
All-valid input uses the same typed scan as the compact direct mode. Nullable
input intersects each pair of bitmap words, masks tail bits, and reads only
the set lanes. The call allocates no preparation storage, retains no view,
and writes each count in threshold order.

The direct CPU factory validates the same extent, row limit and bitmap shape.
It then compacts jointly valid rows into two owned contiguous signed arrays.
It borrows the inputs during preparation and ignores bitmap bits outside the
logical extent. The direct scan adds the conjunction of its two comparisons
to a count for each threshold pair, in input order.

The indexed CPU factory borrows those compact rows, orders them by the first
coordinate and constructs levels of contiguous sorted second-coordinate
blocks. Level zero contains individual rows. A stage merges adjacent blocks
into aligned blocks of twice the width, including a shorter final block.
A query finds the strict suffix of first-coordinate matches with
`upper_bound`. It partitions that suffix into disjoint aligned blocks and
sums the second-coordinate strict suffix lengths. Ties, duplicates and
signed extremes follow the same relation as the direct scan.

| CPU state and guard | Event and outcome |
| --- | --- |
| Direct factory with at most 100,000 rows and valid extents | Return an owned compact batch, including an empty batch. Invalid extents return `invalid_argument`. Over-limit input returns `limit` before allocation. |
| Indexed factory with a live compact batch | Return a complete owned index. Both factories return `limit` on allocation failure and publish no partial owner. |
| Live prepared owner, `q <= 128` with equal output extent | Write exactly `q` counts. Reject a size limit or shape mismatch before writing caller output. |
| Idle move, destruction or reassignment | Transfer or release the arrays. A moved-from CPU owner admits reassignment and destruction. |

Compaction copies only jointly valid values, and every sorted block preserves
the multiset of its corresponding logical rows. The aligned blocks chosen by
a query cover the qualifying suffix exactly once. Each count fits an unsigned
32-bit value under the 100,000-row limit. The direct arrays hold at most
200,000 BIGINTs. The indexed arrays hold at most 100,000 first coordinates
and 18 times 100,000 second coordinates, plus up to 100,000 transient pairs
in preparation. Report logical bytes retained by each prepared owner, with
container capacity, allocator overhead and transient storage reported
separately where measured. The indexed result uses at most a logarithmic
number of block searches, each logarithmic in block size. Queries borrow
disjoint threshold and result extents, allocate no scratch, and retain no
views.

## Refinement and evidence obligations

Compare each exact count with a CPU predicate oracle. Cover independently
nullable columns, strict ties, both signed extremes, empty calls, duplicates,
word and tile tails, maximum rows and threshold counts, repeated calls with
changing thresholds, replacement batches, checked rejection preserving prior
state, and transferred ownership. Test the native dispatch ordering and
reported counts on the admitted host. Compare prepare plus cold invocation
and calls against reused input with the same CPU inputs and results. Include
a prepared CPU algorithm for threshold pairs alongside an unindexed scan.
Driver failure injection, performance on additional device families, and SQL
publication or resource-policy integration remain separate obligations.

[Metal buffer arguments](https://developer.apple.com/documentation/metal/mtlcomputecommandencoder) · [Metal synchronization](https://developer.apple.com/documentation/metal/resource-synchronization)

## Four-threshold tiles

- Status: [I] private opt-in experiment implemented after model review

The opening operation selects one of two first-dispatch modes. The default
uses one threshold per threadgroup. The explicit four-threshold mode shares
each row's value and validity loads among four independent comparisons in a
threadgroup. Both modes use the existing row tiles, and multi-tile work uses
the same partial layout, buffer barrier and second dispatch. The mode is fixed for the owner's lifetime and
moves with the owner. SQL placement and result delivery remain outside the
experiment.

| From / guard | Event and effects | Outcome and next state |
| --- | --- | --- |
| `opening`, outside the two admitted mode values | Reject the mode before opening native resources | `invalid_argument`, no owner |
| `opening`, with an admitted mode | Create its first-dispatch pipeline and the existing finalization pipeline. Validate execution width and threadgroup capacity for both. | The existing opening outcomes and resource ownership apply. Successful opening fixes the mode and enters `ready`. |
| `prepared` in four-threshold mode, with nonempty admitted extents | Round the transient threshold pairs up to a multiple of four, initialize the padding, and dispatch one threadgroup per row tile and four adjacent threshold indices. Write exactly `q` logical result indices through direct one-tile completion or the existing barrier and finalization. | `encoded` or the existing command/encoder failure outcome. |
| Empty extents, rejected input, completion, move or destruction | Use the existing transitions. | The existing outcomes and preservation guarantees apply. |

Each row assigned to a thread contributes independently to four unsigned
accumulators. The first pass reduces the four sums componentwise within each
SIMD group, synchronizes the SIMD-group totals in threadgroup storage, and
reduces them componentwise to one total per threshold. The leader writes
`partials[(4 * group_y + component) * tiles + group_x]` for multi-tile work,
or the corresponding final result for a single tile, only for indices less
than `q`. The four-threshold groups partition the logical threshold indices;
each logical result or partial is written once, and finalization never reads a padded
index. Row guards and the bitmap extent remain those of the single-threshold
mode. Each component is at most the tile's row count, and a final result is at
most `n`. Because the maximum threshold count is a multiple of four, padding
does not increase the maximum bound of 12.8 million comparisons of predicate
pairs or the reserved numerical buffer capacity. Both modes submit one or two
dispatches and perform one terminal wait under the same completion contract.

Run both modes against the independent CPU predicate, including batch sizes
1, 2, 3, 4, 5, 127 and 128 to exercise padding and reuse after short and long
batches. Preserve the existing row, validity, strict ties, bounds and ownership
cases. Compare the two GPU modes on matching prepared inputs and changing
thresholds, rotate execution order, and verify each vector before accepting
the timed sample. Account for opening, preparation, command encoding, wait
and readback, and keep the CPU comparisons for lifecycle placement.

## Prepared validity and one-tile completion

- Status [I] private refinement after review and native equivalence tests

`prepare` validates the complete input shape before writing native buffers.
For supplied bitmaps it computes their logical intersection and masks unused
bits of the final word. Let `v` be the number of jointly valid rows. A
successful preparation selects one of the following owned representations.

| Guard | Prepared data |
| --- | --- |
| No bitmaps or `v = n` | Copy both columns as dense values with no active bitmap. |
| `v <= floor(n/3)` with `v < n` | Copy exactly the jointly valid pairs in source order. Enumerate set bits within each masked word and advance the output ordinal for each copied pair. Bind the resulting dense length `v` with no active bitmap. |
| `floor(n/3) < v < n` | Copy both original columns and the masked intersection bitmap. Bind length `n` and the active bitmap. |

The compacted representation preserves same-row pairing and contains precisely
the rows the predicate can count. The identity holds for all admitted signed
thresholds and every tiling. Padding bits never cause value reads. The dense,
compacted, and bitmap routes share the same fixed numerical buffers. A checked
rejection reaches no writes, preserves the previous preparation, and retains
the existing error and output transitions. A preparation with no jointly valid
rows reaches the existing synchronous zero-result path.

When the prepared length occupies one row tile, the first dispatch writes each
logical group result directly to the final count buffer. Its groups partition
the threshold indices and no partial participates in a cross-tile sum. CPU
readback follows the same successful command completion check. Prepared lengths
occupying more than one row tile keep the two ordered dispatches and buffer
barrier. Empty requests retain the existing zero-dispatch behavior. This
refinement changes neither the maximum number of comparisons nor buffer
capacity, threshold ordering, or the outcome of a rejected operation.

The native comparison checks exact outputs over dense, sparse, and nearly
dense input, including malformed extents, unused tail bits, all-invalid input,
and compacted lengths immediately below and above the tile boundary. Report
prepared-input latency and preparation plus first invocation, with cold
opening identified separately.

On the Apple M4 fixture with approximately one quarter jointly valid rows,
compaction saved time on large prepared threshold batches and reduced
preparation plus first invocation for 128 pairs. One grouped threshold paid a
preparation penalty on that fixture. The private prepared path is most useful
with reusable input or large threshold batches. SQL placement requires its
own admission and workload evidence.

## Prepared placement for a single threshold pair

- Status [I] private refinement reviewed before implementation

A context fixes an automatic or GPU-only placement mode at opening. Both
modes use the same preparation rules and numerical buffers. Opening rejects
an unknown mode before creating native resources. The GPU-only mode retains
the same dispatches for comparison with the native CPU route.

| Prepared guard | Event and outcome |
| --- | --- |
| Invalid threshold count or result extent | Reject before touching caller output or reading prepared data. |
| Zero prepared rows or empty threshold list | Complete with the existing zero-count operation. |
| Automatic mode with one threshold pair and nonzero rows | Read the existing shared values and active validity, count strict signed matches and write one result. No GPU submission, allocation or retained view. |
| Other admitted nonempty work | Use the existing single- or two-dispatch path and completion rule. |

The host scan runs synchronously under the existing serialized owner
contract. On dense and compacted preparation it combines the two strict
comparisons per row as integer masks. With an active bitmap it iterates each
set bit in the already masked jointly valid words. Values and words are
loaded from the native byte storage with exact-width copies. Each logical
row contributes at most once. The count fits 32 bits under the existing row
bound. Rejected input preserves the prior state and output as before.

Verify exact counts for both modes, strict ties, extrema, bitmap padding and
re-preparation. Compare warm and preparation-plus-first time in native paired
runs over shared data shapes, while keeping startup separate. Automatic
placement is scoped to this private prepared API and needs a native benefit
before promotion. Batches with multiple threshold pairs retain Metal placement.
[Paired placement results](../../../engineering/evidence/native-review-iteration-local-2026-11-30/README.md)
