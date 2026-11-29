# Fixed-width point batches in a transaction

- Status [I] reviewed implementation
- Requirements GFS-TX-001, GFS-TX-TABLE-001, GFS-PAGE-WAL-001
- Decision [ADR 0020](../../adr/0020-fixed-width-point-batches.md)
- Composition [point admission](fixed-width-v2-point-update.md),
  [commit handoff](fixed-width-commit-integration.md) and [same-extent page commit](same-extent-page-commit.md)

The SQL transaction can retain an ordered list of at most 16 fixed-width
edits belonging to its original encoded v2 generation. List entries carry
distinct byte offsets and the original and latest BIGINT values. The visible
private catalog contains the latest values and retains the original layout
coordinates for these statements. Each admitted mutation still uses the
existing binder, point expression evaluator, constraint checks and work
accounting. The database maintains its single catalog and commit authority.

## States and guarded transitions

| State and event | Guard and outcome |
| --- | --- |
| Snapshot, first fixed-width statement | An eligible file transaction without earlier writes evaluates one point against its snapshot. Prepare the private catalog and write-set entry before installing its fixed edit and row. Successful change enters Private Points. |
| Private Points, another eligible statement | Evaluate against the private catalog, which exposes prior SQL edits. Insert the checked offset in sorted order, or update its latest value and retain the original expected bytes. Prepare the edited list and write-set entry before detaching or mutating an inherited row block. If detachment throws, preserve the old list and rows and remove a newly inserted write-set entry. |
| Snapshot or Private Points, ordinary successful mutation | Existing execution and validation install an ordinary candidate. An unsupported statement shape or seventeenth distinct edit selects this path. A failed statement preserves prior candidate and edits. Reads leave the edit list unchanged. |
| Private Points, commit at the same generation | Under the existing commit mutex and dependency checks, include the catalog generation correction. For one edit use the existing fixed-patch call. For several edits, form immutable after-images of touched pages using generation-checked cached reads. Compare every original byte before preparing its replacement, including parts of a split eight-byte field. |
| Private Points, commit after a disjoint generation change | Use complete merged encoding under the existing authority. The staged coordinates cannot address the new catalog. |
| Page preparation, persisted commit or failure | Prepare all descriptors and images before WAL arm. Invoke the existing same-extent page commit once. A pre-arm resource or expected-byte failure preserves the active private owner. Indeterminate storage failure follows the existing poison and termination path. Publication follows successful WAL retirement. |

At most 16 distinct data edits and one generation edit are admitted. Each
data edit touches at most two pages. The generation correction fits its
first page. The temporary owner retains at most 33 image buffers plus
bounded descriptors, all private to the synchronous commit. Image IDs are
sorted and distinct because edits are sorted, disjoint eight-byte ranges.
Each raw image is filled from the original cached generation. No unchanged
logical page outside the touched ranges is read or allocated by the planner.
The file writer may omit after-images equal to its current cache. The
wire bytes, checksum meaning and I/O ordering are defined by the existing
v2 protocols.

No in-place modification can reach a published table. While planning a
private edit, owner serialization excludes borrows of mutable cells and
retains the strong detachment guarantee of DeltaRows. The private row value
is an admitted BIGINT and its replacement and final vector move do not
allocate. Proof of eligible layouts comes from the published generation
and fixed-width shape preservation. Diagnostic order and coded errors retain
precedence from the existing evaluator.

Verify repeated edits of one value, edits across pages and tables, rejection
and rollback after admitted edits, capacity fallback, stale disjoint
generation with shifted offsets, and exact reopened values under the v2
authority. Exercise one WAL apply failure and byte-identical checkpoint
parity. Measure statement staging, commit and process peak RSS against the
exact previous native source. Keep an existing one-point control.
