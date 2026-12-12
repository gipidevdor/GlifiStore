# Appending to a validated transaction candidate

- Status: implemented
- Requirements: GFS-TX-001, GFS-TX-TABLE-001, GFS-STORAGE-001, GFS-PERF-RSS-001
- Composition: [engine concurrency](engine-concurrency.md),
  [private row mutations](borrowed-select-input.md),
  [catalog extent reuse](catalog-size-reuse.md)

This refinement applies to a synchronous `INSERT ... VALUES` on a validated
catalog with a known canonical encoded extent. The transaction borrows either
its pinned published snapshot or its exclusive working candidate. The owner
provides the extent, checked table geometry and any primary-key order witness.
At the first write, require an empty key sequence or a checked order witness
for a keyed append. After admission, create a private candidate that shares the
snapshot's unchanged rows. The complete candidate path handles other shapes.

Status [I] for the packed integer preparation refinement. A fully positional
parameter batch on a BIGINT table validates and borrows bound values directly.
The checked table geometry bounds the number of cells by the engine's cell
limit and the one-step parameter evaluation budget. Every supplied argument
must correspond to exactly one parsed parameter in schema and statement
order. Every argument must already hold a signed BIGINT. The admitted view
borrows precisely the call's argument span through installation. Its values
remain stable while the transaction prepares writable blocks and copies their
integers. For a keyed batch,
check strict extension of the admitted prefix while visiting key arguments.
An inversion may require the ordinary duplicate check, so discard the
speculative batch and run the complete candidate path for its diagnostics.

The append preparation mode admits tables without a primary key. It also admits
a delta-only `BIGINT` or `TEXT` primary key when the existing sequence is strictly
increasing and the staged keys extend that sequence. TEXT uses the same byte
ordering as its ordinary membership check. The first preparation
can borrow checked key order from the pinned table. Within an existing
candidate the ordinary preparation may also verify a prefix by traversal.
The transient append witness belongs to the exact candidate table. It is
cleared when a different successful mutation replaces the candidate; the
shared lookup has its own owner and invalidation rules. A failed statement
preserves any prior witness.

Ordinary INSERT preparation also bounds newly owned TEXT payloads before
copying them into candidate rows. The caller's arguments and the admitted
statement retain their own storage. One candidate borrows a leaf or owns its
scalar evaluation scratch until it either consumes the remaining 64 MiB
staging allowance or records only that TEXT value's size. An omitted value
marks the current row as impossible to stage. Its remaining expressions still
bind and evaluate in written order, then its column coercions run in schema
order. A discarded TEXT value follows the same type and extent validation
using its size. Once that row has no earlier checked error, reject it with
the statement TEXT staging limit. No later row or speculative append retry is needed.
Row limits, parameter validation and canonical catalog measurement keep
their separate admission points.

A positional batch for a delta with TEXT and BIGINT columns can check its
already typed arguments directly. The same row and work limits bound the
shape. Each cell has the exact active alternative or an admitted NULL.
Check declared text lengths and the cumulative TEXT allowance without owning
another value. An argument that requires coercion, a parameter index that
differs from the flat position, or a failed limit check uses ordinary
preparation to preserve diagnostics. For a unary TEXT key, compare its
arguments with the prior last live key and each other in slot order. For a
composite key, compute the existing checked successor order from borrowed
rows. A failed key proof leaves the argument span unmodified and uses ordinary
validation. Its canonical size is the sum of the admitted cell widths. Once
the snapshot extent and cell allowance pass their existing checks, copy the
cells into one private flat owner. The caller
prepares all destination blocks and then moves validated cells into aligned
block suffixes. Moving their values cannot throw. Releasing the flat owner
cannot affect keys retained by the new directory.

| Transition | Guard, action and outcome |
| --- | --- |
| visible → ordinary preparation | No checked extent, target absent, unsupported key shape or prefix order, or append outside admitted row, cell or byte bounds. Use the complete candidate path for its result and error precedence. Neither catalog has changed. |
| working → detached append | Use the ordinary parameter checks, `VALUES` binding, evaluation, work budget and column coercion. Retain admitted rows in temporary owning storage. If the current row crosses the staged TEXT allowance, complete its ordered checks before rejecting it. Check strict key extension when applicable. A non-admitted key order selects ordinary preparation. |
| detached append → admitted | Verify the existing table's row and cell bounds and preserve the existing extra-parameter check after value coercion and primary-key checks. Verify aggregate geometry and count only new canonical encoded value bytes from the known extent using the current codec. The delta-count field has fixed width and the schema is unchanged. |
| visible → checked integer view | A native delta or a generic keyed schema consisting of BIGINT columns admits the proof. In one pass, validate each row width, parameter index and exact BIGINT value. An unqualified value shape uses the ordinary append. An inversion uses complete preparation. |
| checked integer view → admitted | Check the same global cell and snapshot bounds. Each admitted signed cell adds the existing fixed tag and payload width. Check the calculation before installing the batch. |
| visible → checked boxed view | Match the positional leaves to exact schema-order arguments, bound retained TEXT bytes and prove key order. Preserve existing fallback if any guard fails. |
| checked boxed view → admitted | Pass the exact canonical extent through the existing snapshot admission. Own only the incoming cells in a flat buffer. |
| admitted → extended working | Create the private catalog for a first write, prepare the write-set entry and allocate any directory, tail copy and new [delta blocks](delta-row-ownership.md). Extend the candidate with the staged rows, update the encoded extent and install the applicable key-order witness. Record the successor RowIds for a persistent table under the V3 publication contract. Return the appended row count. |
| working/detached append/admitted → rejected | Recoverable errors follow the ordinary outcome. If allocation throws during append, remove the write-set entry newly inserted by this statement. The temporary rows are discarded and the previously accepted candidate rows, extent and writes remain observable. |

Older snapshots cannot observe candidate edits. Borrowed schema and key views
do not outlive preparation or the immutable shape that supplies them. Resource
admission retains existing limits. The append count refinement adds the logical
charges of the new values. The [V3 writer](v3-sql-catalog-publication.md) owns file publication.

The candidate may carry its exact remaining global cell allowance. On the first
admitted append without this fact, sum the checked logical dimensions of all
tables. Subsequent fast appends on the same candidate subtract the installed
cell count after checking the available allowance. Reads and rejected
statements preserve the fact. A successful write through any other route
creates a new working value without it. It is local to the transaction and
has no authority over a rebased catalog. This reuses the same global admission
point without scanning unrelated table descriptors again. On a private
owner the table lookup also supplies the writable position used after
admission. A first append to a pinned snapshot resolves its copied table
on the new owner.

For `T` tables, `N` added rows and width `C`, an append with a witnessed
key sequence takes `O(N C + T)` on its first admission, then `O(N C)` while
its candidate retains the allowance. The exact BIGINT path needs constant
temporary space before directory and block preparation. The boxed positional
batch needs one flat allocation for `O(N C)` cells. TEXT checks and ordering
also read the admitted string bytes and may compare adjacent common prefixes.
Ordinary detached
rows need `O(N C)` cells and at most 64 MiB of newly retained TEXT payload
plus one active scalar evaluation and its bounded recursive temporaries.
Rejection in a wide row can add `O(C)` TEXT extents for that row. A first write also copies
`O(T)` table metadata. Directory and tail detachment follow the row ownership
model. A failed batch proof adds at most one pass over the proposed cells
before ordinary preparation. A first statement with no checked key witness
leaves prefix traversal to the ordinary path. Preparation issues no I/O.
Commit and concurrent merge retain their existing bounds.

The admitted view is synchronous and never becomes catalog metadata. Data
is copied in contiguous slices into the existing row format once directory and tail
allocation succeeds. Deletion gaps remain in the row directory, and the
append starts at its physical tail. The row width
divides each slice exactly, and the final row count advances only after the
last copy. A retained reader still owns its original blocks. The catalog
encoder still sees the same type tags, values, row order and fixed count.

Verify exact agreement with full `validate_catalog` and complete encoding for
all admitted types. Exercise mixed base and delta with no key, sorted and
unordered keys, duplicates, missing and extra parameters, late `VALUES`
failure, global cell and snapshot bounds, and read-your-writes after rejection.
Exercise wrong parameter counts and types, explicit column order and
expressions for scalar fallback, and native copies crossing partial blocks.
TEXT staging witnesses cover the checked byte limit, a competing error in
the decisive row, and preserving earlier private values after rejection.
Native evidence should separate staging from durable commit or use a memory
workload, and record both batched insertion latency and process RSS scope.
