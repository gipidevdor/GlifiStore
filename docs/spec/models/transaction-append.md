# Appending to a validated transaction candidate

- Status: implemented
- Requirements: GFS-TX-001, GFS-TX-TABLE-001, GFS-STORAGE-001, GFS-PERF-RSS-001
- Composition: [engine concurrency](engine-concurrency.md),
  [private row mutations](borrowed-select-input.md),
  [catalog extent reuse](catalog-size-reuse.md)

This refinement applies to a synchronous `INSERT ... VALUES` on an already
validated private working catalog. Its exclusive owning transaction retains its
published snapshot, candidate, exact v2 encoded extent and write set. Existing
rows and schema remain stable during preparation. Candidate ownership and
unchanged schema establish the validity of those rows, so validation can focus
on the append. The fallback is the complete candidate path.

The append preparation mode admits tables without a primary key. It also admits
a delta-only `BIGINT` primary key when the existing sequence is strictly
increasing and the staged keys extend that sequence. The first preparation
checks existing key order, and later appends may use an order witness tied to
the same table in the same exclusive candidate. Any other successful mutation
replaces the candidate and retires that witness. No witness is persisted or
published. A failed statement preserves any prior witness.

| Transition | Guard, action and outcome |
| --- | --- |
| working → ordinary preparation | No validated exclusive candidate, target absent, unsupported key shape or prefix order, or an append outside admitted row, cell or byte bounds. Use the complete candidate path for the existing result and error precedence. Neither catalog has changed. |
| working → detached append | Use the ordinary parameter checks, `VALUES` binding, evaluation, work budget and column coercion. Store the results in temporary owning rows. Check strict key extension when applicable. A non-admitted key order selects ordinary preparation. |
| detached append → admitted | Verify the existing table's row and cell bounds and preserve the existing extra-parameter check after value coercion and primary-key checks. Verify aggregate geometry and count only new canonical encoded value bytes from the known extent using the current codec. The delta-count field has fixed width and the schema is unchanged. |
| admitted → extended working | Prepare the write-set entry and allocate any directory, tail copy and new [delta blocks](delta-row-ownership.md). Extend the candidate with the staged rows, update the encoded extent and install the applicable key-order witness. Clear any earlier fixed-point plan and transient persisted-coordinate metadata for the modified layout. Return the appended row count. |
| working/detached append/admitted → rejected | Recoverable errors follow the ordinary outcome. If allocation throws during append, remove the write-set entry newly inserted by this statement. The temporary rows are discarded and the previously accepted candidate rows, extent and writes remain observable. |

Older snapshots cannot observe candidate edits. Borrowed schema and key views
do not outlive preparation or the immutable shape that supplies them. Resource
admission retains existing limits. Both modes use the same v2 encoding and
commit authority. The append count refinement follows from adding the canonical
sizes of the appended values and preserving every earlier encoded field width.

Verify exact agreement with full `validate_catalog` and complete encoding for
all admitted types. Exercise mixed base and delta with no key, sorted and
unordered keys, duplicates, missing and extra parameters, late `VALUES`
failure, global cell and snapshot bounds, and read-your-writes after rejection.
Native evidence should separate staging from durable commit or use a memory
workload, and record both batched insertion latency and process RSS scope.
