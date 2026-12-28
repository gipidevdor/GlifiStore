# Durable V3 transport concurrent with pinned SELECTs

This refinement of [concurrent V3 SELECT](v3-concurrent-select.md),
[durable SQL snapshots](v3-durable-sql-snapshots.md) and
[file ownership](v3-file-root-ownership.md) allows a prepared durable writer
to transfer its admitted after-images while checked readers continue on
published immutable roots. It retains the complete WAL, qualified
[anchor installation](v3-alternating-durable-anchors.md) and
retirement protocol. The SQL publication point and
recovery outcomes remain those of the ordinary V3 commit.

## Authority and guarded transitions

The database owns a writer mutex and the shared/exclusive file-metadata gate.
Every active-file mutation, physical commit planning and reclamation takes
writer ownership before exclusive gate ownership. The
writer releases the writer mutex only after it has completed its operation
and any publication or rejection. Read calls admit one of the existing
bounded SELECT lanes then enter shared gate ownership. Transaction-private
mutation and layout preparation use the same [lane admission](v3-concurrent-private-preparation.md).
They do not acquire the writer mutex. The first lane's binding cache remains exclusive to its
admitted reader or a writer holding the exclusive gate. No writer accesses
reader cache entries during released gate ownership.

| State and guard | Action | Outcome |
| --- | --- | --- |
| Single bounded primary writer, exact retained owner equals current published epoch | Keep writer ownership. Prepare the private catalog plan using its immutable source and ordinary checked positional reads. Pass no shared checkpoint cache. | Readers can finish with the currently published generation. A rejected plan returns the original error without opening a physical commit. |
| Captured bounded group, every observation and [immutable checkpoint](v3-bounded-group-commit.md#exact-predecessor-under-writer-ownership) qualified at the exact current root | Keep writer ownership through the complete union proof and positional preparation. Borrow the first admitted checkpoint and no mutable cache. Acquire the ordinary exclusive gate only after a fully prepared candidate. | Prior committed readers can finish while the group is checked. A stale or unqualified capture retains ordinary exclusive preparation. |
| Opt-in [paged consolidation](v3-paged-consolidation.md), capture or successor encoding | Serialize each phase separately under writer ownership. Capture through immutable positional reads into private scratch. Release writer ownership between phases. Revalidate selected descriptors against the latest protected catalog before producing private images. | Concurrent readers see only published roots. A stale selection or private failure discards the candidate before arm. |
| Prepared private plan | Acquire exclusive gate while retaining writer ownership before publication preparation, file commit or access to the first reader lane. | The serialized writer retains the exact base and no intermediate state can escape. |
| Other writer enters private preparation | Acquire writer ownership and exclusive file gate. Validate health, observations, resource limits, target images and the ordinary checked file commit plan. Prepare the eventual SQL publication before arm. | One private successor or the ordinary checked pre-arm rejection. |
| File transport prepared | Complete ordinary frame checks, Reserve and RootSet transition checks, complete target-root verification, registry admission and all other pre-arm obligations. Retain the checked target owner privately. | No newly published root. |
| Prepared transport, caller supplies its owned exclusive gate, new tail only or sole admitted predecessor RootSet reused; no other reused, reclaimed or Reserve-consuming coordinates | Prove nonintersection with readable retained roots at the existing allocation authority. For predecessor reuse, check its actual old envelope before publishing the temporary immutable retired-address claim; a declined optional check retains exclusive transport. Arm the writer's local transport phase and release only the exclusive file gate. Writer serialization, image ownership and database lifetime remain held. | A transport window in which readers can acquire shared file access while the writer performs the unchanged WAL/home transfer. |
| Prepared transport, any other placement or no gate authority | Keep the exclusive gate throughout the ordinary installation. | The ordinary serialized transport, including general reclamation/credit reuse. |
| Transport window, healthy published file | SELECTs use their exact already pinned or currently published root, private lane and the existing checked snapshot reads. The writer transfers WAL and after-images, installs and synchronizes the target according to its anchor mode, and retires the WAL. It touches no reader-visible file metadata or clean-cache state while the gate is open. | Old-root SQL results and ordinary transfer outcomes. No reader can acquire the private target. |
| Successful transport | Reacquire exclusive gate and retire the optional retired-address claim before evicting reused cache addresses or adopting the prepared target anchor, RootSet and epoch. Publish construction evidence, SQL generation and accounting under writer ownership and exclusive gate. | The ordinary durable successor becomes visible only after its complete acknowledgement. |
| Armed error or allocation failure | Reacquire the exclusive gate, mark terminal file poison and publish database poison before returning the existing indeterminate outcome. Keep old SQL publication unmodified. Unwind private image and target owners. | Later admitted readers and writers encounter the ordinary indeterminate rejection; already completed old-root reads retain their values. |
| Before-arm rejection | Keep both durable files and the preceding publication unchanged. Release any acquired gate and writer ownership. | The original error and retry contract. |

The individual bounded planner needs only the writer mutex for read authority:
every mutation of file state, file cache, current root, accounting and health
requires that same mutex throughout. SQL readers and private DML use positional
reads, per-lane scratch and separate checkpoint cache admission. Only a group
can inspect the checkpoint slot under its own mutex at admission. No writer
uses the mutable slot or lane caches during private positional planning. The exact owner precludes
rebasing. The current root remains registered throughout. A reader can only pin
an already published generation and cannot lower the observed reuse floor.
The later exclusive physical admission rechecks ordinary successor validity
and page placement. There is one exclusive acquisition and no lock upgrade.
Consolidation borrows the extent read-only and uses private cursors, checked
positional reads, scratch and candidate images. It never uses the lane caches
or the shared checkpoint cache. Worker admission retains its ordinary serial
fallback on contention. Every callback settles before gate acquisition.
The two private phases retain their ordinary work, space and I/O bounds.
The publication phase acquires the gate once before file mutation. A reader
already admitted may delay publication. Pause a private scratch write and
then, on a fresh attempt, a private scratch read. Verify published and
pinned SQL while paused, pre-arm rejection and the ordinary retry.

The point planner retains its original time, I/O and space bounds. Rebased
and unqualified plans retain exclusive validation. Pause the first physical
catalog read during point commit and require both pinned and fresh SELECTs
to finish before resuming the writer. Check successor visibility and reopen.

### Direct statement planning [I]

The single durable writer is the sole authority changing the file. It
keeps readers on the preceding checked SQL publication while it evaluates
and constructs a statement-local candidate. This is a gate boundary,
not an additional authorization to change data.

| State and guard | Action | Observable outcome |
| --- | --- | --- |
| Direct autocommit UPDATE or DELETE, writer acquired, health checked | Under writer ownership alone compare the captured generation with the current one. Use the existing positional catalog and retained-epoch cursors, checked private selections, statement cells, scratch and image owners. | Same invalid input, checked file failure, declined shape or fully private candidate. An old generation declines through the ordinary planner. |
| Declined or failed direct route | Unwind the temporary borrows before ordinary transaction admission or error return. | No gate acquisition for the declined plan, no shared cache read, receipt, mutation, extra observation or statement replay after an error. |
| Eligible keyless VALUES, writer already owns its exact checked extent | Release the gate after ordinary source admission. Keep the existing private expression and scratch work and run the checked suffix accounting, scratch error check, locator and image preparation in that same private interval. | Rejection leaves the published catalog intact. The optional writer-owned accounting remains a proof about the base. |
| Private candidate accepted | Take the exclusive gate while retaining the writer mutex, before consulting the mutable checkpoint, preparing publication or installing any image. | Ordinary placement validation, commit and receipt rules, including terminal poison. No ordinary statement error may be delayed behind the new gate acquisition. |

The file anchor, RootSet, owner registry, scratch-independent limits and
catalog authority cannot change under continuous writer ownership. Physical
catalog reads borrow the main descriptor for checked positional I/O only.
The optional predecessor destination uses the ordinary registry floor.
No reader can create an older epoch, and a disappearing pin can only make
more addresses available. Physical admission still verifies every reused
coordinate before transfer. First-lane bindings, checkpoint owners,
publication, cache invalidation and WAL admission remain exclusive.
A subsequent private transaction may plan concurrently and take the
ordinary later write conflict. No stronger ordering between overlapping
statements or different observers' first I/O failures is promised.

Let N be reached rows, P the pages read, E the expression work, D staged
bytes and F the planned frames. Keep the original cursor, lookup, rebuild,
charged work and scratch bounds including the existing O(N) selection
bitmap and optional second walk. All P positional reads, O(E) work and
O(D + F times frame size) private transfers remain charged to this writer.
Additional bounded synchronization uses O(1) space. A failed trial plus
ordinary evaluation pays both prefixes. Exact UPDATE and DELETE defer
one exclusive acquisition to the publication path. Appends keep their
early binding and extent acquisition. There is no bound on waiting for
active readers, on competing writers or on elapsed I/O. Exercise a reader
of the published table while a direct native planning read is suspended,
including a retained transaction, a busy maintenance probe, definite I/O
rejection, independent retry and exact reopened results.

A live database owner retains the native file, publication owner and gate
through all accesses. The file's synchronous commit borrows the exclusively
owned gate only for the admitted transfer; it reacquires the gate before
returning, including on rejected transport and allocation exceptions. Raw
storage callers without that authority keep their existing serialization.
No callback can reenter a writer, borrow a target epoch, change the file
owner or retain the gate reference beyond the synchronous operation.

The writer-local armed phase distinguishes post-arm diagnostic mapping from
terminal poisoned-file health. During an ordinary transport window the
published file's health, current anchor, roots, current epoch, registry and
clean cache remain stable. Existing snapshot admissions check that stable
health and the exact registered epoch. A terminal failure becomes visible
under the gate before the failed writer returns. Reads completed before
that transition may return old-root results, which remain valid independent
of the recovery choice. The database never publishes an indeterminate
successor. As with ordinary serialized access, later readers reject poison
even if their transaction was pinned earlier. No native handle closes or
changes its descriptor during a transport window.

## Nonintersection proof and allocation scope

For checked base generation g, each already retained readable epoch has
high water at most the base extent. Fresh tail frames have IDs strictly
beyond that extent. The fixed anchor slots may be rewritten because SQL
snapshot readers use the retained checked RootSet and page coordinates,
not the mutable on-disk anchor slots. Existing file read guards prohibit
content access to a RootSet or base Reserve credit. Main I/O uses checked
positional transfers to disjoint reached bytes; WAL operations use its
separate retained descriptor. Sync and retirement keep the ordinary order.
In the admitted [deferred home profile](v3-deferred-home-checkpoint.md),
the overlapped fresh transfer finishes after the WAL synchronization and
the new epoch publishes while the checked home anchor is still pending.
The subsequent checkpoint holds exclusive file authority and synchronizes
the latest home boundary before retiring the bounded prefix.

The additional admitted reused address is the exact predecessor RootSet
under the [RootSet retirement](v3-root-set-retirement.md) rule. That rule
confirms its reference and incarnation, absence of raw page pins, and
absence of any live epoch at or below its birth before transport. The base
RootSet remains untouched. During the window, the unpublished target is
private, and any newly acquired SQL snapshot is either the unchanged
published base or a root already held by an active transaction. A retired
publication node still eligible for a hazard-acquisition handshake owns its
epoch strongly. Thus no new pin can resurrect an expired epoch below the
checked floor after retirement admission. Independent release only reduces
the set of protected epochs. The existing typed content traversal never
follows another epoch's predecessor as content. Reader access to the
retired address cannot overlap the new RootSet incarnation.

For predecessor reuse, the additional pre-arm envelope check proves the
exact old identity, birth and RootSet role. The temporary claim is immutable
while the gate is open. If malformed content traversal reaches that physical
ID, after the ordinary snapshot admission guards it receives the ordinary
old-envelope role mismatch for its exact reference, or identity/birth
mismatch for another birth. This prevents a torn or newer RootSet image
from changing the reached malformed-reference diagnostic during installation.
Only the existing immutable-owner qualification applies to faults that could
occur on omitted rereads of the just-checked old envelope. Declining the
optional check changes no ordinary commit outcome or allocation permission.

The initial overlap route rejects every other reused address and reclamation
shape, retaining exclusive gate ownership for those ordinary writes even
when prior allocation proofs would admit them physically. No page-reuse
permission changes. This admission is checked only after ordinary successor
and allocation validation and before the transfer window begins.

## Bounds and verification obligations

Writer ownership is serialized from its existing dependency and image
preparation through definitive publication. Shared SELECT admission retains
its existing P-lane bound, cursor and logical work limits, with no new
worker, file or snapshot registry. The additional synchronization costs
one writer mutex and at most one release/reacquisition of the exclusive gate
per eligible commit. The admission checks use the already bounded frame
classification and retirement witness; no new graph traversal or image copy
is required. The optional checked predecessor envelope adds at most one
fixed-size page read and scratch image. With F committed frames and B page bytes, the writer's
ordinary O(FB) transfer work and all durability barriers remain unchanged.
Readers blocked on ordinary preparation or final exclusive gate acquisition still
incur scheduling-dependent delay; eligible physical sync/transfer time no
longer occupies the gate. Retained space and page I/O bounds remain the
ordinary per-reader, writer and root-registry limits, apart from constant
synchronization state. Fairness, lock-free operation and bounded wall time
are not established by this refinement.

Verify deterministic old-root queries while the writer is paused after
WAL synchronization and during main anchor installation. Include a pinned
older epoch that forces fresh tail allocation and an admitted predecessor
RootSet reuse with no older pin. Verify exact row and page-result oracles
before, during and after transport, writer exclusivity, terminal poison
and reopen recovery after injected post-arm failure. Keep the existing
fault-boundary oracle for all returned-error cuts, including allocation
failure while forming diagnostics. Verify exclusive fallback for credit or
reclamation frames separately. Run native correctness and race profiles;
qualify mixed and serial workload timing, read tail latency, write latency
and RSS with the same durability settings and exact acknowledgement oracle.
