# Concurrent V3 SELECT over one file authority

This refinement of the [durable SQL snapshot](v3-durable-sql-snapshots.md),
[file root ownership](v3-file-root-ownership.md) and
[engine concurrency](engine-concurrency.md) models permits independent
synchronous SELECT calls on one database owner to overlap their read-only
file operations. The SQL result, work debit, encounter order, binding and
first-error contract remain those of the selected scalar or relational
operator. The existing immutable publication and one file authority still
select and retain the exact committed generation for each statement or
explicit transaction.

## Ownership and guarded transitions

At durable open, allocate one bounded array of SELECT cache lanes. Its
size P equals the already admitted maximum participants, from one to
sixteen (default one to eight according to native hardware concurrency).
A lane owns one scalar cache (including its binding, point, range, count,
sum, grouping and TEXT gap entries) and one relational range cache. The
first lane is also the writer's existing binding authority. Each lane has
one mutex admitting a single caller and its binding-cache owner is neither
copied nor moved. The file-owner mutex admits shared SELECT and
[private preparation](v3-concurrent-private-preparation.md) access and
exclusive active-file mutation access. The file, lane array, epoch
registry and published generation remain owned by the same live database.

| State and guard | Action | Result |
| --- | --- | --- |
| Prepared SELECT, exact committed or transaction-pinned epoch | Preserve the ordinary parameter and health-check order. Try each lane once, in fixed order; when all lanes are busy, wait for the first lane. No file lock is held during this admission. | One private lane admission, with at most P simultaneous admitted readers. |
| Lane admitted | Acquire shared file ownership. Writer acquisition uses its separate writer mutex then exclusive file ownership and never acquires a lane lock. | A stable healthy-file check and immutable file/epoch registry access, or the ordinary poison rejection. A queued lane owner exposes no cache data before it acquires the file lock. |
| Secondary lane under the shared lock | Copy only the first lane's writer-published construction metadata when its weak owner differs. Construction entries are fixed-size values, published only under exclusive file access. | Optional canonical extent belonging to this file and exact published epoch. No shared mutable binding entry, observation, point, window or relational result is copied or borrowed across lanes. |
| Shared reader, checked retained epoch and caller-owned lane | Execute the ordinary scalar or relational SELECT. Use checked snapshot page, row and directory reads into cursor-private scratch and private result/spool owners. The native positional read never changes the file's seek position or its clean-page cache. Bindings and learned results stay in the held lane. The original owner/generation, resource, parameter and SQL checks still govern every reuse. | Owning result or ordinary first reached diagnostic. Transaction-private rows remain owned by the invoking thread-confined transaction. |
| SELECT completion, rejection or unwind | Release shared file access after the cursor, private result preparation and borrowed binding state complete; release the lane last. | No shared cache modification by a retired invocation and no leaked admission on failure. |
| Exclusive active-file mutation, commit, file health transition or reclamation | Acquire writer ownership, wait for admitted shared operations to leave the gate, then install or publish under exclusive ownership. A single bounded writer can privately plan against its exact published epoch under writer ownership before acquiring the exclusive gate, using only immutable file reads. A prepared [durable transport](v3-durable-read-overlap.md) can temporarily release only the file gate. The writer may access the first lane's binding cache only while holding the exclusive gate. | One unchanged transactional publication authority, ordinary epoch registration/reclamation and poison rules. |

Lane acquisition and file ownership always follow the same order. No
operator acquires another lane, upgrades shared ownership, or starts an
internal worker batch requiring the file lock. A transaction's root can
outlive a read admission. The file remains live through read completion
because the public handle or transaction retains the database owner. The
shared gate protects reader access to `File::Impl` health and registry fields;
no shared metadata mutation, pin-cache update or registry registration may
overlap this access. Checked physical durable transfers may overlap under the
separate writer authority and its nonintersection admission. Registry membership and control-block comparisons are
read-only under this gate. Other strong owners can release independently.
Darwin's checked positional read borrows a stable descriptor and distinct
scratch buffers, with per-call transferred-byte and error state.

Construction metadata is not a cache of row values. It references only
writer-acknowledged, exact-generation table descriptors; every lane checks
actual registered ownership before using it. Other optional proofs are
learned independently and keep their weak epoch owner and normal bounded
admission. Older entries never supply another owner or numeric generation;
writer publication need not enumerate and invalidate every private lane.
All readers of the old root preserve its original catalog and checked
views. Indeterminate publication poisons the file under exclusive access;
a later admitted reader rechecks health even when its epoch was pinned
before that publication.

## Bounds and verification obligations

Admission probes at most P lane mutexes and waits on at most one lane,
followed by one shared file lock. There is no unbounded per-thread cache,
queue of internal work, polling or new worker. At most P SELECT operations
can hold file access concurrently. Clients waiting for a lane retain no
shared file access. Mutex scheduling and writer or reader fairness are
properties of the native synchronization implementation; bounded admission
work and P active readers or private preparations establish neither FIFO service nor starvation
freedom. No lock-free assertion is made for SELECT, writer progress or the
whole database operation. The existing publication handshake and epoch
lifetime remain independently bounded.

For C the retained per-lane cache extent (four schema bindings of at most
128 columns and 16 KiB schema streams, at most two fixed 32-cell point hits
per binding, one optional eight-page [point memo](v3-paged-table-read.md#bounded-native-point-page-memo)
per lane, four short ordered windows and four
relational ranges of at most 64 KiB retained BIGINT values each, bounded
projection ordinals and names, and the fixed count, sum, grouping and TEXT
gap entries), retained optional cache space is O(PC),
plus O(P) synchronization state and the unchanged registry bound. Only a
file-backed owner allocates lanes. The first lane preserves the serial
reader/writer cache handoff, including when P = 1. Secondary lanes copy at
most four fixed construction descriptors on owner change. Each invocation
has the same independent row, cell, SQL work, file request and result
limits as before. If one admitted operation needs time T, private space S
and file reads R, its costs remain T plus bounded admission, S and R;
up to P active operations use the sum of their independent costs. There is
no increased file-read allowance or skipped canonical validation due to
concurrent access. Waiting time is scheduling-dependent. The lane strategy
must be qualified with paired native Release observations, including serial
controls and competing writers.

Verify simultaneous scalar point and relational reads on the same public
handle with distinct arguments and exact values, while another thread
publishes a mutation. Retain an old explicit transaction across publication
and compare it with new autocommit results. Exercise private overlays,
consolidated and row storage, validation errors and admission with more
callers than lanes. Run the native correctness and race profiles. Measure
latency, completed throughput and process RSS independently of setup and
maintain the original concurrent fixture's sequence and rollback oracle.
