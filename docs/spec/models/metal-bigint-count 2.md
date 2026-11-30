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
inactive, closed}` and `Q0={opening}`. The mode is explicit opt-in Metal on
macOS. Data includes the native pipelines, queue and buffers, optional active
row count and bitmap flag, and temporary per-call arguments. One owner holds
the native resources. Input views live through `prepare`, and threshold and
result views live through `count` with disjoint referents. Callers serialize
use, movement and destruction of each owner. Neither call retains views.

| From / guard | Event and effects | Outcome and next state |
| --- | --- | --- |
| `opening` with macOS 11 or later, unified Apple family 7 or later, and admitted pipeline limits | Compile Metal Shading Language 2.3 kernels, create queue and pipelines, allocate buffers for maximum work | Deliver owner in `ready` with no active batch. Device or pipeline shape outside admission yields `unsupported`. Startup resource or native failures release the acquired resources and return the corresponding error. |
| `ready` or `prepared`, valid equal extents `0 <= n <= 100,000` | `prepare` copies the available rows and intersects the supplied validity information | `ok`; enter `prepared`, including the empty batch. |
| `ready` or `prepared`, invalid prepare shape | Check limits, column lengths and bitmap extents before any native writes | `limit` or `invalid_argument`; retain the previous state and active batch. |
| `prepared`, matching result extent and `0 <= q <= 128` | `count` builds temporary copied threshold words. For empty rows or thresholds, write the defined empty sum without submitting native work. Otherwise encode the two reduction dispatches with a buffer barrier. | `ok` in `prepared` for the empty cases, or enter `encoded`. Failed command or encoder creation returns `execution` with the prepared batch and caller output intact. |
| `encoded` | Commit one command buffer | Enter `submitted`. |
| `submitted`, successful completion | Wait for completion, then copy exactly `q` counts from the shared result buffer | `ok`; reenter `prepared`. |
| `submitted`, failed completion | Wait concludes with a native error. Caller results and prepared buffers remain available for the next operation. | `execution`; reenter `prepared` without writing caller output. |
| Any `count` lacking active preparation or with invalid extents | Check the threshold limit, owner/prepared state and output length before command encoding | `limit` or `invalid_argument` with state and caller output intact. |
| `ready`, `prepared` or `inactive` | Observe reserved numerical Metal buffer bytes | Return total capacity of the owned buffers, or zero for an inactive owner. State stays the same. |
| `ready`, `prepared` or `inactive` | Transfer all resources and batch metadata on move, or release owned resources on destruction | The source becomes `inactive` on move. `inactive` rejects preparation and counting. Destruction enters `closed`. |

## Safety, bounds and progress

- Each first-dispatch group covers one contiguous tile of at most 1,024 rows
  and one threshold. Its 128 threads partition row offsets into disjoint
  stride classes. A thread tests bounds before reading a row or bitmap word.
  SIMD-group sums are combined in threadgroup storage. Both pipelines admit a
  thread execution width of 32 and at least 128 threads per threadgroup.
- The group leader writes one partial into the private working buffer.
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
