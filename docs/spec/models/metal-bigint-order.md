# Experimental ordering of tagged BIGINT values on Metal

- Status: implemented after prior review as an opt-in, private experiment
- Requirements: GFS-PLATFORM-001, GFS-OPT-001, GFS-CPP-POLICY-001
- Authority: [platform boundary](platform-boundary.md), [SELECT ordering](select-ordering.md)

## Workload and contract

The experiment builds a permutation for a single column of current engine
`Value` cells containing BIGINT or NULL. It borrows the values and a disjoint
output span of 32-bit row ordinals for one synchronous call. It accepts zero
through 100,000 rows and output extent equal to row count. Integer ordering is
signed and supports both directions. NULL rank depends solely on the requested
placement. Equal keys, including NULLs, use the original ordinal as a final
ascending key. The total order is a deterministic member of the current SQL
ordering relation, where equal keys have unspecified relative order.

This target is a private, explicitly enabled comparison. SQL ordering composes
projection, comparison-budget accounting and slicing in one call, so replacing
its sort would require a separate refinement of all three operations. The
experiment produces ordinals without moving SQL result rows or publishing any
change to snapshots, transactions or files.

## States, resources and transitions

`M=(Q,D,Σ,→,Q0,Inv,Out)` has `Q={opening, ready, packed, submitted, inactive, closed}`
and `Q0={opening}`. Events are startup, ordering, submission, completion, move
and destruction. Data comprises the optional native context, borrowed spans
during a call, requested ordering, padded extent and operation timings. Outputs
are a ready owner, a verified command completion with copied ordinals and
timings, or a checked argument, availability, resource or execution error.
The ready owner contains a command queue, a local tile pipeline, a global
exchange pipeline and one reusable shared buffer. Comparison and stable radix
are separate CPU measurement modes in the benchmark. They share the same
external ordering relation and have no GPU resources.

| From and guard | Action and outcome |
| --- | --- |
| `opening`, macOS 11 or later, unified GPU of Apple family 7 or later | Compile the two built-in shaders, acquire both pipelines, queue and a checked buffer sized for 131,072 entries. Transfer the ready owner. Setup failure returns a checked error and releases all acquired objects. |
| `opening`, unsupported macOS version or device | Return `unsupported` and release acquired objects. The build option is admitted only on macOS. |
| `opening`, unknown placement | Return `invalid_argument` before opening native resources. |
| `ready`, invalid row count or output size | Return `limit` or `invalid_argument` before output publication. |
| `ready`, empty input with matching output | Return zero timings and preserve readiness. |
| `ready`, valid nonempty input and current owner | Pack signed, normalized keys, NULL ranks and original ordinal into the native buffer. A cell of another type returns `invalid_argument` with its row offset and leaves the owner ready for the next call. An ordered automatic batch completes on the host. Otherwise pad to a power of two with a minimum of 512 entries and enter `packed`. |
| `packed`, native encoder and command acquired | Encode a local bitonic sort, then ordered global and local exchanges on a single command buffer. Commit once and wait for completion. |
| `submitted`, successful completion | Copy exactly the unpadded ordinals to the caller; report wall-clock packing, encoding and waiting, and result copy durations, alongside the GPU command timestamps. Return to `ready`. |
| `packed`, command or encoder creation failure; `submitted`, completion error | Return `execution` without writing output. Native work is idle and the owner returns to `ready` before the caller sees a result. |
| `ready` or `inactive`, move | Move all resources as a single owner. The source enters `inactive`. A moved-from owner rejects ordering with `invalid_argument`. |
| `ready` or `inactive`, destruction | Release the resources currently owned and enter `closed`. |

## Invariants and progress

- Four separate unsigned 32-bit words describe each transient entry: category,
  high normalized key, low normalized key and ordinal. The CPU writes words in
  shader lane order. Signed comparison is preserved by flipping the sign bit;
  direction is applied by complementing the normalized value for descending
  order. Only padding has category `2`; every input NULL or value has category
  `0` or `1`. The capacity is 2 MiB for the buffer plus GPU objects.
- Within a stage, disjoint compared pairs cover the fixed padded extent exactly
  once. Each local comparison level synchronizes threadgroup memory. Global
  levels and local finishes are ordered within one serial compute pass, with a
  buffer barrier between dependent dispatches. Reading results follows the
  completion status check. The caller owns all referenced values and serializes
  operations and movement on the synchronous owner.
- After each bitonic merge stage, each stage-sized run is monotonic in its
  prescribed direction. The last run is ascending in the encoded total order.
  Every original ordinal occurs once. Padding follows every real value, even
  for descending keys and NULLs last. Compare-and-exchange does not expose
  intermediate entries outside the native buffer. A maximum input uses at most
  45 dispatches. An individual command wait has no wall-clock guarantee.

## Verification and residual scope

Compare exact output permutations against a signed-value CPU comparison oracle
for extrema, duplicate keys, NULL placement, both directions, empty and uneven
tile boundaries, including 100,000 rows. Check output preservation after invalid
extents, unsupported tags and a moved-from owner. GPU program success depends
on Apple hardware, shaders and resource ordering. Driver fault injection and
physical performance on additional device families remain open. The C++ owner
allocation guard preserves `limit` if its diagnostic text cannot allocate.
Other error diagnostics follow the normal C++ string-allocation contract.

The benchmark times tagged-cell input to ordinal output for the CPU comparison,
stable CPU radix using normalized keys and the native path. Compare the complete
permutation after every sample. Report native setup separately and report the
packing, waiting, device execution and ordinal-read phases alongside total
latency. This isolates the key-ordering stage. A future end-to-end SQL evaluation
also needs projection, the existing comparator work budget and moving result
rows. [Metal synchronization](https://developer.apple.com/documentation/metal/resource-synchronization)

## Already ordered input

- Status [I] implemented after review and paired native validation

Opening selects automatic or GPU-only placement. Automatic placement tests
monotonicity while packing the existing normalized, ordinal-tagged keys. It
can complete on the host only after every row is admitted and every adjacent
key is nondecreasing. The resulting permutation is exactly the sequence of
source ordinals, including duplicate values and NULL keys. The call uses the
existing buffer and requires no additional allocation. Packing and ordinal
output are reported separately, with zero command and GPU durations.

A tail-pair probe can disqualify the host route before scanning a long ordered
prefix. An inverted or invalid tail pair selects ordinary packing, where tag
diagnostics keep their input order. A first inversion during packing ends the
monotonicity test and uses the existing GPU submit and completion protocol.
Rejected cell types and bad extents leave caller output untouched.
GPU-only mode preserves the command path as a matched comparison. Native
witnesses cover the four direction and NULL placement combinations, stable
ties, invalid later cells, inversions at the end, context reuse and paired
timings over ordered and unordered input.
[Native paired evidence](../../../engineering/evidence/native-review-followup-local-2026-11-30/README.md)
